#include "core.hpp"

#include <QDBusConnection>
#include <QDBusMessage>
#include <QDateTime>
#include <QDir>
#include <QGuiApplication>
#include <QHash>
#include <QJsonDocument>
#include <QRegularExpression>
#include <QSaveFile>
#include <QScreen>
#include <QStandardPaths>
#include <QTextDocumentFragment>

#include <algorithm>

namespace
{
const auto PLAYLIST_ID = u"wel-favorites"_s;

QString config(const QString& name) {
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + u'/' + name;
}
QString statePath() { return config(u"wallpaper-engine-linux/state.json"_s); }
QString optionsPath(const QString& wid) { return config(u"wekde/wallpaper/"_s + wid + u".json"_s); }

QByteArray readFile(const QString& path) {
    QFile f(path);
    if (! f.open(QIODevice::ReadOnly)) return {};
    QByteArray data = f.readAll();
    if (data.startsWith("\xef\xbb\xbf")) data.remove(0, 3);
    return data;
}

QString text(const QJsonValue& v) { return v.toVariant().toString(); }

QJsonObject merged(QJsonObject a, const QJsonObject& b) {
    for (auto it = b.begin(); it != b.end(); ++it) a[it.key()] = it.value();
    return a;
}

QJsonObject withoutNulls(QJsonObject o) {
    for (auto it = o.begin(); it != o.end();) it = it->isNull() ? o.erase(it) : it + 1;
    return o;
}

QByteArray js(const QJsonValue& v) {
    // QJsonDocument only writes arrays and objects, so wrap the value and strip the brackets.
    const auto t = QJsonDocument(QJsonArray { v }).toJson(QJsonDocument::Compact);
    return t.mid(1, t.size() - 2);
}

QJsonArray toArray(const QList<int>& list) {
    QJsonArray a;
    for (int i : list) a << i;
    return a;
}

/// A new value each time, for the plugin settings that only signal a change.
qint64 tick() { return QDateTime::currentMSecsSinceEpoch() % (1LL << 31); }

QString projectKind(const QJsonObject& project) {
    const auto kind = text(project["type"_L1]).toLower();
    // Some old official wallpapers do not declare a type.
    if (kind.isEmpty() && text(project["file"_L1]).endsWith(u".json") && project["category"_L1] != "Asset"_L1)
        return u"scene"_s;
    return kind;
}
} // namespace

const QJsonObject& defaults() {
    static const QJsonObject d {
        { u"Fps"_s, 30 },          { u"PauseMode"_s, 2 },    { u"ScreenSaverPolicy"_s, 1 },
        { u"MuteAudio"_s, true },  { u"Volume"_s, 50 },      { u"MouseInput"_s, true },
        { u"SystemAudioCapture"_s, true }, { u"RenderScale"_s, 100 }, { u"MsaaMode"_s, 0 },
        { u"SwitchTimer"_s, 30 },  { u"DisplayMode"_s, 1 },  { u"BackgroundColor"_s, u"#000000"_s },
        { u"Speed"_s, 1.0 },       { u"VideoBackend"_s, 1 }, { u"MpvPowerSaving"_s, false },
        { u"PauseFilterByScreen"_s, true }, { u"PauseOnBatPower"_s, false }, { u"PauseBatPercent"_s, 0 },
        { u"PlaylistNotifyOnAdvance"_s, false },
    };
    return d;
}

const QJsonObject& uiDefaults() {
    static const QJsonObject d {
        { u"language"_s, u"en"_s }, { u"theme"_s, u"dark"_s },   { u"accent"_s, u"#3f9cff"_s },
        { u"thumbSize"_s, 180 },    { u"scrollSpeed"_s, 1.0 },   { u"titles"_s, true },
        { u"animate"_s, true },     { u"applyOnClick"_s, true }, { u"shuffle"_s, true },
    };
    return d;
}

QJsonObject readJson(const QString& path) { return QJsonDocument::fromJson(readFile(path)).object(); }

void writeJson(const QString& path, const QJsonObject& data) {
    QDir().mkpath(QFileInfo(path).path());
    QSaveFile f(path);
    if (! f.open(QIODevice::WriteOnly) || f.write(QJsonDocument(data).toJson()) < 0 || ! f.commit())
        throw Fail { L::tr("Cannot save %1: %2").arg(path, f.errorString()) };
}

// '#', '%' and '?' must be encoded or Qt cuts the file name short.
QString fileUrl(const QString& path) { return QString::fromLatin1(QUrl::fromLocalFile(path).toEncoded()); }

QString cleanText(const QJsonValue& value, const QJsonObject& locale) {
    QString t = text(value);
    t         = text(locale.value(t).isString() ? locale.value(t) : QJsonValue(t));
    if (t.contains(u'<') || t.contains(u'&')) t = QTextDocumentFragment::fromHtml(t.replace(u"<"_s, u" <"_s)).toPlainText();
    static const QRegularExpression blank(u"[\\s\u3164\uFFFC\\x{00A0}]+"_s, QRegularExpression::UseUnicodePropertiesOption);
    return t.replace(blank, u" "_s).trimmed();
}

QStringList steamLibraries() {
    const auto  home = QDir::homePath();
    QStringList roots { home + u"/.local/share/Steam"_s, home + u"/.steam/steam"_s,
                        home + u"/.var/app/com.valvesoftware.Steam/.local/share/Steam"_s };
    static const QRegularExpression entry(u"\"path\"\\s+\"([^\"]+)\""_s);
    for (const auto& root : QStringList(roots)) {
        const auto vdf = QString::fromUtf8(readFile(root + u"/steamapps/libraryfolders.vdf"_s));
        for (const auto& m : entry.globalMatch(vdf)) roots << m.captured(1).replace(u"\\\\"_s, u"\\"_s);
    }
    return roots;
}

/// Every installed wallpaper. Workshop "Asset" items are editor parts and are left out.
QList<QJsonObject> scan(const QString& library) {
    struct Project {
        QString     origin;
        QFileInfo   folder;
        QJsonObject json;
    };
    const auto              we = library + u"/steamapps/common/wallpaper_engine/projects/"_s;
    QHash<QString, Project> projects;
    for (const auto& [origin, base] :
         { std::pair { u"Workshop"_s, library + u"/steamapps/workshop/content/"_s + APPID },
           { u"Official"_s, we + u"defaultprojects"_s }, { u"Local"_s, we + u"myprojects"_s } })
        for (const auto& folder : QDir(base).entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot))
            if (const auto json = readJson(folder.filePath() + u"/project.json"_s); ! json.isEmpty())
                projects[folder.fileName()] = { origin, folder, json };

    QList<std::pair<QString, QJsonObject>> found;
    for (const auto& [wid, project] : projects.asKeyValueRange()) {
        const auto& json = project.json;
        if (json["category"_L1] == "Asset"_L1) continue;
        const bool isPreset = json["preset"_L1].isObject();
        const auto baseId   = isPreset ? text(json["dependency"_L1]) : wid;
        const auto base     = projects.constFind(baseId);
        const auto folder   = project.folder.filePath();
        QString    kind, file, problem, target = folder;
        if (base == projects.constEnd()) {
            problem = L::tr("This is a preset of wallpaper %1, which is not installed.").arg(baseId);
        } else {
            target = base->folder.filePath();
            kind   = projectKind(base->json);
            file   = text(base->json["file"_L1]);
            if (kind == u"application")
                problem = L::tr("Application wallpapers are Windows programs and cannot run here.");
            else if (kind != u"scene" && kind != u"video" && kind != u"web")
                problem = L::tr("This type of wallpaper is not supported.");
            else if (! QFileInfo(target + u'/' + file).isFile() &&
                     ! (kind == u"scene" && QFileInfo(target + u"/scene.pkg"_s).isFile()))
                problem = L::tr("The wallpaper file is missing. Download it again from Steam.");
        }
        const auto preview = text(json["preview"_L1]);
        const auto title   = text(json["title"_L1]);
        const auto rating  = text(json["contentrating"_L1]);
        QJsonArray tags;
        for (const auto t : json["tags"_L1].toArray()) tags << text(t);
        QJsonObject item {
            { u"id"_s, wid },
            { u"title"_s, title.isEmpty() ? wid : title },
            { u"type"_s, kind },
            { u"origin"_s, project.origin },
            { u"folder"_s, folder },
            { u"file"_s, target + u'/' + file },
            { u"problem"_s, problem },
            { u"preview"_s, ! preview.isEmpty() && QFileInfo(folder + u'/' + preview).isFile()
                                ? fileUrl(folder + u'/' + preview) : QString() },
            { u"animated"_s, preview.endsWith(u".gif", Qt::CaseInsensitive) },
            { u"tags"_s, tags },
            { u"rating"_s, rating.isEmpty() ? u"Everyone"_s : rating },
            { u"isPreset"_s, isPreset },
            { u"base"_s, target },
            // Creation time: Steam changes the modification time when it updates a wallpaper.
            { u"added"_s, (project.folder.birthTime().isValid() ? project.folder.birthTime() : project.folder.lastModified()).toMSecsSinceEpoch() },
        };
        if (isPreset) item[u"preset"_s] = withoutNulls(json["preset"_L1].toObject());
        found.emplaceBack(item["title"_L1].toString().toCaseFolded() + u'\n' + wid, item);
    }
    std::ranges::sort(found, {}, &std::pair<QString, QJsonObject>::first);
    QList<QJsonObject> items;
    for (auto& f : found) items << std::move(f.second);
    return items;
}

std::pair<QJsonObject, QStringList> importWeConfig(const QString& library) {
    const auto  we = readJson(library + u"/steamapps/common/wallpaper_engine/config.json"_s);
    QJsonObject general;
    for (const auto v : we)
        if (v["general"_L1].isObject()) {
            general = v["general"_L1].toObject();
            break;
        }
    const auto  user = general["user"_L1].toObject();
    QJsonObject out;
    if (user["fps"_L1].isDouble()) out[u"Fps"_s] = std::clamp(user["fps"_L1].toInt(), 5, 240);
    const auto stops = [&](QLatin1StringView key) {
        return user[key] == "pause"_L1 || user[key] == "stop"_L1;
    };
    if (! user.isEmpty())
        out[u"PauseMode"_s] = stops("playbackfocus"_L1)        ? 4
                              : stops("playbackmaximized"_L1)  ? 2
                              : stops("playbackfullscreen"_L1) ? 5
                                                               : 0;
    static const QHash<QString, int> msaa { { u"none"_s, 1 }, { u"x2"_s, 2 }, { u"x4"_s, 4 } };
    if (const int m = msaa.value(user["msaa"_L1].toString())) out[u"MsaaMode"_s] = m;
    QStringList favorites;
    for (const auto f : general["browser"_L1]["explore"_L1]["favorites"_L1].toArray())
        if (f.isDouble() || f.isString()) favorites << text(f);
    return { out, favorites };
}

namespace plasma
{
QVariantList call(const QString& service, const QString& path, const QString& iface,
                  const QString& method, const QVariantList& args) {
    auto msg = QDBusMessage::createMethodCall(service, path, iface, method);
    msg.setArguments(args);
    const auto reply = QDBusConnection::sessionBus().call(msg, QDBus::Block, 8000);
    if (reply.type() == QDBusMessage::ErrorMessage) throw Fail { reply.errorMessage() };
    return reply.arguments();
}

static QString script(const QByteArray& code) {
    return call(u"org.kde.plasmashell"_s, u"/PlasmaShell"_s, u"org.kde.PlasmaShell"_s,
                u"evaluateScript"_s, { QString::fromUtf8(code) }).value(0).toString();
}

QJsonArray screens() {
    QStringList keys = defaults().keys();
    keys << u"WallpaperWorkShopId"_s << u"ActivePlaylistId"_s;
    const auto raw = script(R"(
        var out = [];
        desktops().forEach(function (d) {
            if (d.screen < 0) return;
            var g = screenGeometry(d.screen), c = {};
            d.currentConfigGroup = ["Wallpaper", )" + js(PLUGIN) + R"(, "General"];
            )" + js(QJsonArray::fromStringList(keys)) + R"(.forEach(function (k) { c[k] = String(d.readConfig(k, "")); });
            out.push({screen: d.screen, plugin: d.wallpaperPlugin, config: c,
                      x: g.x, y: g.y, width: g.width, height: g.height});
        });
        print(JSON.stringify(out));)");
    QList<QJsonObject> list;
    for (const auto v : QJsonDocument::fromJson(raw.toUtf8()).array()) {
        auto       s    = v.toObject();
        const bool ours = s["plugin"_L1] == PLUGIN;
        s[u"name"_s]    = L::tr("Screen %1").arg(s["screen"_L1].toInt() + 1);
        for (const auto* q : QGuiApplication::screens())
            if (q->geometry().topLeft() == QPoint(s["x"_L1].toInt(), s["y"_L1].toInt())) s[u"name"_s] = q->name();
        s[u"id"_s]       = ours ? s["config"_L1]["WallpaperWorkShopId"_L1].toString() : QString();
        s[u"rotating"_s] = ours && ! s["config"_L1]["ActivePlaylistId"_L1].toString().isEmpty();
        list << s;
    }
    std::ranges::sort(list, {}, [](const QJsonObject& s) {
        return std::pair { s["x"_L1].toInt(), s["y"_L1].toInt() };
    });
    QJsonArray out;
    for (const auto& s : list) out << s;
    return out;
}

void configure(const QList<int>& screens, const QJsonObject& values, const QString& plugin, bool onlyActive) {
    script("var screens = " + js(toArray(screens)) + ", values = " + js(values) + ", plugin = " + js(plugin) +
           ", ours = " + js(PLUGIN) + ", onlyActive = " + js(onlyActive) + R"(;
        desktops().forEach(function (d) {
            if (screens.indexOf(d.screen) < 0) return;
            if (onlyActive && d.wallpaperPlugin !== ours) return;
            d.currentConfigGroup = ["Wallpaper", ours, "General"];
            for (var k in values) d.writeConfig(k, values[k]);
            if (d.wallpaperPlugin !== plugin) d.wallpaperPlugin = plugin;
        });)");
}
} // namespace plasma

Core::Core(): state(readJson(statePath())) {
    for (const auto& root : steamLibraries())
        if (QFileInfo(root + u"/steamapps/common/wallpaper_engine/assets"_s).isDir()) {
            library = QFileInfo(root).canonicalFilePath();
            break;
        }
    if (! library.isEmpty()) {
        setLanguage(ui()["language"_L1].toString());
        rescan();
    }
    if (! state.contains("settings"_L1)) {
        const auto [imported, favorites] = importWeConfig(library);
        state[u"settings"_s]             = merged(defaults(), imported);
        state[u"original"_s]             = QJsonObject();
        setFavorites(favorites);
    }
}

const QJsonObject* Core::find(const QString& wid) const {
    const auto it = std::ranges::find_if(items, [&](const QJsonObject& i) { return i["id"_L1] == wid; });
    return it == items.end() ? nullptr : &*it;
}

const QJsonObject& Core::need(const QString& wid) const {
    if (const auto* item = find(wid)) return *item;
    throw Fail { L::tr("Wallpaper %1 is not installed.").arg(wid) };
}

QString Core::workshopDir() const { return library + u"/steamapps/workshop/content/"_s + APPID; }

QStringList Core::favorites() const { return state["favorites"_L1].toVariant().toStringList(); }

void Core::setFavorites(const QStringList& list) {
    state[u"favorites"_s] = QJsonArray::fromStringList(list);
    save();
}

QJsonObject Core::settings() const { return merged(defaults(), state["settings"_L1].toObject()); }

QJsonObject Core::ui() const { return merged(uiDefaults(), state["ui"_L1].toObject()); }

void Core::setLanguage(const QString& language) {
    const auto dir = library + u"/steamapps/common/wallpaper_engine/locale/"_s;
    m_locale       = readJson(dir + u"ui_en-us.json"_s);
    if (language == u"es") m_locale = merged(m_locale, readJson(dir + u"ui_es-es.json"_s));
}

void Core::save() const { writeJson(statePath(), state); }

void Core::rescan() { items = scan(library); }

/// Keeps a copy of the Plasma config and remembers which plugin each screen had before the first change.
void Core::backup(const QList<int>& ids) {
    const auto dir = config(u"wallpaper-engine-linux/backups"_s);
    if (! QFileInfo::exists(dir)) {
        const auto name = u"plasma-org.kde.plasma.desktop-appletsrc"_s;
        QDir().mkpath(dir);
        QFile::copy(config(name), dir + u'/' + name + QDateTime::currentDateTime().toString(u".yyyyMMdd-HHmmss"));
    }
    auto original = state["original"_L1].toObject();
    for (const auto s : plasma::screens())
        if (ids.contains(s["screen"_L1].toInt()) && s["plugin"_L1] != PLUGIN)
            original[QString::number(s["screen"_L1].toInt())] = s["plugin"_L1];
    state[u"original"_s] = original;
    save();
}

void Core::apply(const QList<int>& screens, const QString& wid) {
    const auto item = need(wid);
    if (const auto problem = item["problem"_L1].toString(); ! problem.isEmpty()) throw Fail { problem };
    backup(screens);
    if (item["isPreset"_L1].toBool() && ! options(wid).contains("user_props"_L1))
        setOptions(wid, { { u"user_props"_s, item["preset"_L1] } });
    plasma::configure(screens, merged(settings(), {
        { u"SteamLibraryPath"_s, fileUrl(library) },
        { u"ActivePlaylistId"_s, QString() },
        { u"UserPaused"_s, false },
        { u"WallpaperWorkShopId"_s, wid },
        { u"WallpaperSource"_s, fileUrl(item["file"_L1].toString()) + u'+' + item["type"_L1].toString() },
    }));
}

void Core::restore(const QList<int>& screens) {
    for (int s : screens)
        plasma::configure({ s }, {}, state["original"_L1][QString::number(s)].toString(u"org.kde.image"_s), true);
}

/// Rotates the favorites with a playlist of the plugin.
void Core::rotate(const QList<int>& screens, bool on) {
    QJsonArray ids;
    for (const auto& f : favorites())
        if (const auto* i = find(f); i && (*i)["problem"_L1] == ""_L1 && ! (*i)["isPreset"_L1].toBool())
            ids << QJsonObject { { u"workshop_id"_s, f } };
    if (on && ids.size() < 2) throw Fail { L::tr("Mark at least two wallpapers as favorites to rotate them.") };
    const auto now = QDateTime::currentSecsSinceEpoch();
    if (on) {
        const auto path = config(u"wekde/playlists.json"_s);
        auto       data = readJson(path);
        QJsonArray lists;
        for (const auto p : data["playlists"_L1].toArray())
            if (p["id"_L1] != PLAYLIST_ID) lists << p;
        lists << QJsonObject { { u"id"_s, PLAYLIST_ID }, { u"name"_s, u"Favorites"_s }, { u"mode"_s, ui()["shuffle"_L1].toBool() ? u"shuffle"_s : u"sequential"_s },
                               { u"created"_s, now },    { u"modified"_s, now },
                               { u"interval_min"_s, settings()["SwitchTimer"_L1] }, { u"items"_s, ids } };
        data[u"playlists"_s] = lists;
        if (! data.contains("version"_L1)) data[u"version"_s] = 1;
        writeJson(path, data);
    }
    // Reload first: the plugin cannot activate a playlist it has not read yet.
    plasma::configure(screens, { { u"PlaylistsReloadSeq"_s, tick() } }, PLUGIN, true);
    plasma::configure(screens, { { u"ActivePlaylistId"_s, on ? PLAYLIST_ID : QString() } }, PLUGIN, true);
}

void Core::updateRotation() {
    QList<int> rotating;
    for (const auto s : plasma::screens())
        if (s["rotating"_L1].toBool()) rotating << s["screen"_L1].toInt();
    if (rotating.isEmpty()) return;
    try {
        rotate(rotating, true);
    } catch (const Fail&) { // fewer than two favorites left
        rotate(rotating, false);
    }
}

void Core::forget(const QString& wid) {
    auto list = favorites();
    if (list.removeAll(wid)) {
        setFavorites(list);
        updateRotation();
    }
    QList<int> showing;
    for (const auto s : plasma::screens())
        if (s["id"_L1] == wid && ! s["rotating"_L1].toBool()) showing << s["screen"_L1].toInt();
    restore(showing);
}

QJsonObject Core::options(const QString& wid) const { return readJson(optionsPath(wid)); }

void Core::setOptions(const QString& wid, const QJsonObject& changes) {
    writeJson(optionsPath(wid), withoutNulls(merged(options(wid), changes)));
    // Makes the screens showing this wallpaper read its options again.
    QList<int> showing;
    for (const auto s : plasma::screens())
        if (s["id"_L1] == wid) showing << s["screen"_L1].toInt();
    if (! showing.isEmpty())
        plasma::configure(showing, { { u"PerOptChanged"_s, tick() } });
}

QJsonObject Core::rawProperties(const QJsonObject& item, QByteArray* source) const {
    const auto data = readFile(item["base"_L1].toString() + u"/project.json"_s);
    if (source) *source = data;
    return QJsonDocument::fromJson(data)["general"_L1]["properties"_L1].toObject();
}

void Core::resetOptions(const QString& wid) {
    // Write the original values: a running wallpaper only applies the keys it receives.
    const auto  item = need(wid);
    const auto  raw  = rawProperties(item);
    QJsonObject values;
    for (auto it = raw.begin(); it != raw.end(); ++it)
        if (it->toObject().contains("value"_L1)) values[it.key()] = it.value()["value"_L1];
    const QJsonValue none;
    QJsonObject      changes { { u"user_props"_s, merged(values, item["preset"_L1].toObject()) } };
    for (const auto& key : { u"display_mode"_s, u"background_color"_s, u"volume"_s, u"mute_audio"_s, u"speed"_s,
                             u"view_zoom"_s, u"view_x"_s, u"view_y"_s })
        changes[key] = none;
    setOptions(wid, changes);
}

QVariantList Core::properties(const QString& wid) const {
    const auto* item = find(wid);
    if (! item) return {};
    QByteArray source;
    const auto raw   = rawProperties(*item, &source);
    const auto saved = merged((*item)["preset"_L1].toObject(), options(wid)["user_props"_L1].toObject());
    // Same "order": keep the order of the file, which QJsonObject loses.
    QList<std::tuple<double, qsizetype, QVariant>> found;
    for (auto it = raw.begin(); it != raw.end(); ++it) {
        if (! it->isObject()) continue;
        const auto   p     = it->toObject();
        const auto   key   = it.key();
        const auto   label = cleanText(p["text"_L1], m_locale);
        const auto   type  = text(p["type"_L1]).toLower();
        QVariantList choices;
        for (const auto o : p["options"_L1].toArray())
            if (o.isObject())
                choices << QVariantMap { { u"label"_s, cleanText(o["label"_L1], m_locale) },
                                         { u"value"_s, o["value"_L1].toVariant() } };
        found.emplaceBack(p["order"_L1].toDouble(), source.indexOf("\"" + key.toUtf8() + "\""), QVariantMap {
            { u"key"_s, key },
            { u"type"_s, type.isEmpty() ? u"text"_s : type },
            { u"text"_s, label.isEmpty() ? key : label },
            { u"value"_s, (saved.contains(key) ? saved[key] : p["value"_L1]).toVariant() },
            { u"condition"_s, text(p["condition"_L1]) },
            { u"min"_s, p["min"_L1].toVariant().isValid() ? p["min"_L1].toVariant() : 0 },
            { u"max"_s, p["max"_L1].toVariant().isValid() ? p["max"_L1].toVariant() : 100 },
            { u"step"_s, p["step"_L1].toVariant() },
            { u"fraction"_s, p["fraction"_L1].toBool() },
            { u"options"_s, choices },
        });
    }
    std::ranges::sort(found, {}, [](const auto& f) { return std::pair { std::get<0>(f), std::get<1>(f) }; });
    QVariantList out;
    for (auto& f : found) out << std::move(std::get<2>(f));
    return out;
}
