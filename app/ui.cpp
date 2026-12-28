#include "ui.hpp"

#include "workshop.hpp"

#include <QCoreApplication>
#include <QDBusConnection>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFileInfo>
#include <QHttp1Configuration>
#include <QImage>
#include <QJsonDocument>
#include <QNetworkReply>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThreadPool>

#include <memory>

namespace
{
const auto    CONTROL = u"com.github.captsilver.WallpaperEngine"_s; // D-Bus name of the running plugin
constexpr int THUMB_JOBS = 16, THUMB_QUEUE = 80;

QString thumbDir() {
    return QStandardPaths::writableLocation(QStandardPaths::GenericCacheLocation) + u"/wallpaper-engine-linux/thumbs/"_s;
}

QNetworkRequest request(const QUrl& url) {
    QNetworkRequest r(url);
    r.setHeader(QNetworkRequest::UserAgentHeader,
                u"Mozilla/5.0 (X11; Linux x86_64) AppleWebKit/537.36 (KHTML, like Gecko) Chrome/140 Safari/537.36"_s);
    r.setTransferTimeout(20000);
    QHttp1Configuration http;
    http.setNumberOfConnectionsPerHost(THUMB_JOBS);
    r.setHttp1Configuration(http);
    return r;
}

QString netError(QNetworkReply* reply) {
    if (reply->error() == QNetworkReply::NoError) return {};
    const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    return status == 429 ? L::tr("Steam asks to wait a little between searches.")
           : status >= 400 ? L::tr("Steam answered with an error (%1).").arg(status)
                           : L::tr("Cannot connect to the Steam Workshop.");
}

QString toJson(const QList<QJsonObject>& items) {
    QJsonArray a;
    for (const auto& i : items) a << i;
    return QString::fromUtf8(QJsonDocument(a).toJson(QJsonDocument::Compact));
}
} // namespace

Backend::Backend(Core& c): core(c) {
    m_reload.setSingleShot(true);
    m_reload.setInterval(1500);
    connect(&m_reload, &QTimer::timeout, this, &Backend::rescan);
    if (hasLibrary()) m_watcher.addPath(core.workshopDir());
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, &m_reload, qOverload<>(&QTimer::start));
    m_save.setSingleShot(true);
    m_save.setInterval(500);
    QDBusConnection::sessionBus().connect(CONTROL, u"/WallpaperEngine"_s, CONTROL, u"WallpaperChanged"_s, this, SLOT(refresh()));
    connect(&m_save, &QTimer::timeout, this, [this] { attempt([this] { core.save(); }); });
    refresh();
}

Backend::~Backend() {
    if (! m_save.isActive()) return;
    try {
        core.save();
    } catch (const Fail& f) {
        qWarning().noquote() << f.text;
    }
}

void Backend::attempt(const std::function<void()>& action, const QString& done) {
    try {
        action();
        if (! done.isEmpty()) Q_EMIT message(done, false);
    } catch (const Fail& f) {
        Q_EMIT message(f.text, true);
    }
    refresh();
}

void Backend::refresh() {
    QJsonArray now;
    try {
        now = plasma::screens();
    } catch (const Fail&) {
    }
    if (now == m_screens) return;
    m_screens = now;
    Q_EMIT screensChanged();
}

void Backend::rescan() {
    core.rescan();
    Q_EMIT itemsChanged();
}

QString Backend::items() const { return toJson(core.items); }

void Backend::apply(const QList<int>& screens, const QString& wid) {
    attempt([&] { core.apply(screens, wid); });
}

void Backend::restore(const QList<int>& screens) {
    attempt([&] { core.restore(screens); }, L::tr("Original Plasma wallpaper restored."));
}

void Backend::rotate(const QList<int>& screens, bool on) {
    attempt([&] { core.rotate(screens, on); }, on ? L::tr("Rotating your favorites.") : L::tr("Rotation stopped."));
}

void Backend::toggleFavorite(const QString& wid) {
    auto list = core.favorites();
    if (! list.removeAll(wid)) list << wid;
    attempt([&] {
        core.setFavorites(list);
        core.updateRotation();
    });
    Q_EMIT favoritesChanged();
}

void Backend::setSetting(const QString& key, const QVariant& value) {
    const auto v = QJsonValue::fromVariant(value);
    if (! defaults().contains(key) || v.type() != defaults()[key].type()) return;
    attempt([&] {
        auto all  = core.state["settings"_L1].toObject();
        all[key]  = v;
        core.state[u"settings"_s] = all;
        core.save();
        Q_EMIT settingsChanged();
        QList<int> ids;
        for (const auto s : std::as_const(m_screens)) ids << s["screen"_L1].toInt();
        plasma::configure(ids, { { key, v } }, PLUGIN, true);
        if (key == u"SwitchTimer") core.updateRotation();
    });
}

void Backend::setUi(const QString& key, const QJsonValue& value) {
    auto ui = core.state["ui"_L1].toObject();
    ui[key] = value;
    core.state[u"ui"_s] = ui;
    m_save.start();
    if (key == u"language") {
        core.setLanguage(value.toString());
        Q_EMIT languageChanged(value.toString());
        rescan();
    }
    Q_EMIT uiChanged();
    if (key == u"shuffle") attempt([this] { core.updateRotation(); });
}

void Backend::resetSettings() {
    for (const auto& key : uiDefaults().keys())
        if (const QJsonValue v = uiDefaults()[key]; core.ui()[key] != v) setUi(key, v);
    for (const auto& key : defaults().keys())
        if (const QJsonValue v = defaults()[key]; core.settings()[key] != v) setSetting(key, v.toVariant());
    Q_EMIT message(L::tr("Settings are back to their defaults."), false);
}

bool Backend::hasBattery() const {
    return ! QDir(u"/sys/class/power_supply"_s).entryList({ u"BAT*"_s }).isEmpty();
}

QVariantMap Backend::options(const QString& wid) const {
    auto o = core.options(wid);
    o.remove("user_props"_L1);
    return o.toVariantMap();
}

void Backend::setOptions(const QString& wid, const QVariantMap& changes) {
    attempt([&] { core.setOptions(wid, QJsonObject::fromVariantMap(changes)); });
}

void Backend::setWallpaperProperty(const QString& wid, const QString& key, const QVariant& value) {
    attempt([&] {
        auto props = core.options(wid)["user_props"_L1].toObject();
        if (props.isEmpty()) props = core.need(wid)["preset"_L1].toObject();
        props[key] = QJsonValue::fromVariant(value);
        core.setOptions(wid, { { u"user_props"_s, props } });
    });
}

void Backend::resetOptions(const QString& wid) {
    attempt([&] { core.resetOptions(wid); }, L::tr("Wallpaper options are back to their defaults."));
}

void Backend::pause(bool on) {
    attempt([&] { plasma::call(CONTROL, u"/WallpaperEngine"_s, CONTROL, on ? u"Pause"_s : u"Resume"_s); });
}

bool Backend::paused() const {
    try {
        return plasma::call(CONTROL, u"/WallpaperEngine"_s, CONTROL, u"IsPaused"_s).value(0).toBool();
    } catch (const Fail&) { // no screen has one of our wallpapers
        return false;
    }
}

void Backend::openFolder(const QString& wid) {
    if (const auto* i = core.find(wid)) QDesktopServices::openUrl(QUrl::fromLocalFile((*i)["folder"_L1].toString()));
}

void Backend::openWorkshop(const QString& wid) {
    QDesktopServices::openUrl(QUrl(u"steam://openurl/https://steamcommunity.com/sharedfiles/filedetails/?id="_s + wid));
}

void Backend::openConfigFolder() {
    QDesktopServices::openUrl(QUrl::fromLocalFile(
        QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u"/wallpaper-engine-linux"_s));
}

Explorer::Explorer(Backend& backend): m_backend(backend) {
    m_poll.setInterval(2000);
    connect(&m_poll, &QTimer::timeout, this, &Explorer::check);
    connect(&backend, &Backend::itemsChanged, this, &Explorer::check);
    const QDir dir(thumbDir());
    dir.mkpath(u"."_s);
    const auto old = QDateTime::currentDateTime().addDays(-30);
    for (const auto& f : dir.entryInfoList(QDir::Files))
        if (f.lastModified() < old) QFile::remove(f.filePath());
}

Explorer::~Explorer() {
    QThreadPool::globalInstance()->clear();
    QThreadPool::globalInstance()->waitForDone();
}

void Explorer::search(const QString& text, const QString& sort, const QString& tag, const QStringList& excluded) {
    const workshop::Query query { text.trimmed(), sort, tag, excluded };
    if (query == m_query && m_error.isEmpty()) return;
    m_query = query;
    // The public page leaves out most mature wallpapers; the Steam client shows what the account allows.
    m_viaSteam = ! excluded.contains(u"Mature"_s);
    m_partial  = false;
    ++m_turn;
    m_total = m_loaded = m_waiting = 0;
    m_pages = 1;
    m_wanted.clear();
    m_asked.clear();
    m_items.clear();
    publish();
    more();
}

void Explorer::publish() {
    m_json = toJson(m_items);
    Q_EMIT itemsChanged();
}

void Explorer::more() {
    if (busy() || ! m_query || m_loaded >= m_pages) return;
    m_error.clear();
    if (m_viaSteam) {
        m_waiting = 1;
        Q_EMIT changed();
        const QJsonObject query { { u"text"_s, m_query->text }, { u"sort"_s, m_query->sort }, { u"tag"_s, m_query->tag },
                                  { u"excluded"_s, QJsonArray::fromStringList(m_query->excluded) }, { u"page"_s, m_loaded + 1 } };
        const auto text = QString::fromUtf8(QJsonDocument(query).toJson(QJsonDocument::Compact));
        steam(u"search"_s, text, [this, turn = m_turn](const QString& error, const QByteArray& output) {
            if (turn != m_turn) return; // answer to an older search
            m_waiting       = 0;
            const auto page = QJsonDocument::fromJson(output.trimmed().split('\n').last()).object();
            if (! error.isEmpty() || page.isEmpty()) {
                if (m_loaded) {
                    m_error = error.isEmpty() ? L::tr("Steam is not responding.") : error;
                    Q_EMIT changed();
                    return;
                }
                m_viaSteam = false;
                m_partial  = true;
                return more();
            }
            QList<QJsonObject> items;
            for (const auto i : page["items"_L1].toArray()) items << i.toObject();
            received(m_loaded + workshop::STEAM_PAGES, { { items, page["pages"_L1].toInt(), page["total"_L1].toInt() } });
        });
        return;
    }
    // The first page alone, to show it early; then two at a time to stay ahead of the scroll.
    const int first = m_loaded + 1, last = std::min(m_pages, m_loaded + (m_loaded ? 2 : 1));
    m_waiting       = last - first + 1;
    Q_EMIT changed();
    const auto pages = std::make_shared<QMap<int, workshop::Page>>();
    for (int p = first; p <= last; ++p) {
        auto* reply = m_net.get(request(workshop::browseUrl(*m_query, p)));
        connect(reply, &QNetworkReply::finished, this, [=, this, turn = m_turn] {
            reply->deleteLater();
            if (turn != m_turn) return;
            try {
                if (const auto error = netError(reply); ! error.isEmpty()) throw Fail { error };
                pages->insert(p, workshop::parse(reply->readAll()));
            } catch (const Fail& f) {
                m_error = f.text;
            }
            if (--m_waiting) return;
            if (m_error.isEmpty()) received(last, pages->values());
            else Q_EMIT changed();
        });
    }
}

void Explorer::received(int last, const QList<workshop::Page>& pages) {
    QSet<QString> have;
    for (const auto& i : std::as_const(m_items)) have << i["id"_L1].toString();
    for (const auto& page : pages) {
        m_pages = page.pages;
        m_total = page.total;
        for (const auto& i : page.items)
            if (const auto id = i["id"_L1].toString(); ! have.contains(id)) {
                have << id;
                m_items << i;
            }
    }
    m_loaded = last;
    publish();
    Q_EMIT changed();
}

/// Cached thumbnail, or "" while it downloads (thumbReady follows).
QString Explorer::thumb(const QString& wid, const QString& source) {
    const auto path = thumbDir() + wid + u".jpg"_s;
    if (QFileInfo::exists(path)) return fileUrl(path);
    if (! source.isEmpty() && ! m_asked.contains(wid)) {
        m_asked << wid;
        if (m_wanted.size() == THUMB_QUEUE) m_asked.remove(m_wanted.takeFirst().wid); // the oldest one has scrolled away
        m_wanted << Wanted { wid, source, path };
        loadThumbs();
    }
    return {};
}

void Explorer::loadThumbs() {
    while (m_active < THUMB_JOBS && ! m_wanted.isEmpty()) {
        ++m_active;
        const auto w = m_wanted.takeLast(); // the newest request is the one on view
        // Steam scales photos to 320 px but sends GIFs whole (about 1 MB); the first frame is enough.
        // ponytail: 200 KB covers GIFs of ~256 px; a much larger one would be cut at the bottom.
        auto r = request(QUrl(w.source + u"?imw=320&imh=320&ima=fit&impolicy=Letterbox&letterbox=false"_s));
        r.setRawHeader("Range", "bytes=0-199999");
        auto* reply = m_net.get(r);
        connect(reply, &QNetworkReply::finished, this, [=, this] {
            reply->deleteLater();
            --m_active;
            loadThumbs();
            const auto data = reply->error() == QNetworkReply::NoError ? reply->readAll() : QByteArray();
            QThreadPool::globalInstance()->start([=, this] {
                auto image = QImage::fromData(data);
                if (image.width() > 320) image = image.scaledToWidth(320, Qt::SmoothTransformation);
                const auto tmp = w.path + u".tmp"_s;
                const bool ok  = ! image.isNull() && image.convertToFormat(QImage::Format_RGB32).save(tmp, "JPG", 88) &&
                                QFile::rename(tmp, w.path);
                QMetaObject::invokeMethod(this, [=, this] {
                    if (ok) Q_EMIT thumbReady(w.wid, fileUrl(w.path));
                    else m_asked.remove(w.wid);
                });
            });
        });
    }
}

void Explorer::steam(const QString& action, const QString& argument, const std::function<void(QString, QByteArray)>& done) {
    auto* p = new QProcess(this);
    p->setWorkingDirectory(u"/"_s);
    QTimer::singleShot(45000, p, &QProcess::kill);
    connect(p, &QProcess::finished, this, [=](int code, QProcess::ExitStatus status) {
        p->deleteLater();
        if (status != QProcess::NormalExit) return done(L::tr("Steam is not responding."), {});
        QString error = code ? L::tr("Steam did not accept the change.") : QString();
        static const QRegularExpression failure(u"^ERROR (\\d+) (.+)$"_s, QRegularExpression::MultilineOption);
        if (const auto m = failure.match(QString::fromUtf8(p->readAllStandardError())); code && m.hasMatch()) {
            error = L::tr(m.captured(2).toUtf8());
            if (m.captured(1) != u"0") error += L::tr(" (code %1)").arg(m.captured(1));
        }
        done(error, p->readAllStandardOutput());
    });
    p->start(QCoreApplication::applicationFilePath(), { u"--steam"_s, action, argument });
}

void Explorer::download(const QString& wid) {
    if (m_pending.contains(wid) || ! wid.toULongLong()) return;
    m_pending[wid].start();
    Q_EMIT pendingChanged();
    steam(u"subscribe"_s, wid, [=, this](const QString& error, const QByteArray&) {
        if (error.isEmpty()) return m_poll.start();
        m_pending.remove(wid);
        Q_EMIT pendingChanged();
        Q_EMIT m_backend.message(error, true);
    });
}

/// Cancels the subscription. Steam deletes the files, never this app.
void Explorer::remove(const QString& wid) {
    const auto* item = m_backend.core.find(wid);
    if (! item || (*item)["origin"_L1] != "Workshop"_L1 || m_removing.contains(wid) || ! wid.toULongLong()) return;
    m_removing[wid].start();
    Q_EMIT pendingChanged();
    steam(u"unsubscribe"_s, wid, [=, this](const QString& error, const QByteArray&) {
        if (! error.isEmpty()) {
            m_removing.remove(wid);
            Q_EMIT pendingChanged();
            Q_EMIT m_backend.message(error, true);
            return;
        }
        m_backend.attempt([&] { m_backend.core.forget(wid); });
        Q_EMIT m_backend.favoritesChanged();
        m_poll.start();
    });
}

/// Checks whether Steam has finished downloading or deleting something.
void Explorer::check() {
    const auto& core = m_backend.core;
    const auto  has  = [&](const QString& wid) { return QFileInfo::exists(core.workshopDir() + u'/' + wid + u"/project.json"_s); };
    const auto  scan = [&](const QString& wid) { return core.find(wid) != nullptr; };
    if (sender() == &m_poll) {
        for (const auto& [map, wanted] : { std::pair { &m_pending, true }, { &m_removing, false } })
            for (const auto& wid : map->keys())
                if (has(wid) == wanted && scan(wid) != wanted) return m_backend.rescan(); // comes back here with a fresh list
    }
    const auto drop = [&](auto& map, const QString& wid, const QString& text, bool error) {
        map.remove(wid);
        Q_EMIT pendingChanged();
        Q_EMIT m_backend.message(text, error);
    };
    for (const auto& wid : m_pending.keys()) {
        if (const auto* i = core.find(wid))
            drop(m_pending, wid, L::tr("“%1” is now in your library.").arg((*i)["title"_L1].toString()), false);
        else if (m_pending[wid].hasExpired(30 * 60 * 1000))
            drop(m_pending, wid, L::tr("Steam has not finished a download. Check its Downloads page."), true);
    }
    for (const auto& wid : m_removing.keys()) {
        if (! scan(wid)) drop(m_removing, wid, L::tr("Wallpaper removed."), false);
        else if (m_removing[wid].hasExpired(60 * 1000))
            drop(m_removing, wid, L::tr("You are no longer subscribed, but Steam has not deleted the files yet. It will when it restarts."), true);
    }
    if (m_pending.isEmpty() && m_removing.isEmpty()) m_poll.stop();
}

void Explorer::clearThumbs() {
    qint64 bytes = 0;
    for (const auto& f : QDir(thumbDir()).entryInfoList(QDir::Files)) {
        bytes += f.size();
        QFile::remove(f.filePath());
    }
    m_asked.clear();
    Q_EMIT m_backend.message(L::tr("Freed %1 MB.").arg(bytes / 1048576.0, 0, 'f', 1), false);
}
