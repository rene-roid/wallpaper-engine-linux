#include "workshop.hpp"

#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QUrlQuery>

#include <chrono>
#include <cstdio>
#include <dlfcn.h>
#include <filesystem>
#include <thread>

namespace workshop
{
QUrl browseUrl(const QString& text, const QString& sort, const QString& tag, const QStringList& excluded, int page) {
    static const QHash<QString, std::pair<QString, int>> sorts {
        { u"week"_s, { u"trend"_s, 7 } },         { u"month"_s, { u"trend"_s, 30 } },
        { u"year"_s, { u"trend"_s, 365 } },       { u"recent"_s, { u"mostrecent"_s, 0 } },
        { u"subs"_s, { u"totaluniquesubscribers"_s, 0 } },
    };
    const auto [order, days] = text.isEmpty() ? sorts.value(sort) : std::pair { u"textsearch"_s, 0 };
    QUrlQuery  q { { u"appid"_s, APPID }, { u"section"_s, u"readytouseitems"_s }, { u"browsesort"_s, order },
                   { u"p"_s, QString::number(page) } };
    // QUrlQuery leaves '+' alone and the site would read it as a space.
    const auto add = [&](const QString& key, const QString& value) {
        q.addQueryItem(key, QString::fromLatin1(QUrl::toPercentEncoding(value)));
    };
    if (days) add(u"days"_s, QString::number(days));
    if (! text.isEmpty()) add(u"searchtext"_s, text);
    if (! tag.isEmpty()) add(u"requiredtags[]"_s, tag);
    // Never usable here: Windows programs, editor parts and presets of other wallpapers.
    for (const auto& t : QStringList { u"Application"_s, u"Asset"_s, u"Preset"_s } + excluded) add(u"excludedtags[]"_s, t);
    QUrl url(u"https://steamcommunity.com/workshop/browse/"_s);
    url.setQuery(q);
    return url;
}

Page parse(const QByteArray& html) {
    const Fail changed { L::tr("Steam changed the Workshop page and it can no longer be read.") };
    const auto mark  = QByteArrayLiteral("\"renderContext\":");
    const auto start = html.indexOf(mark);
    if (start < 0) throw changed;
    // The page goes on after the object: Qt reports where it ends, then only that part is parsed.
    const auto      rest = QByteArray::fromRawData(html.constData() + start + mark.size(), html.size() - start - mark.size());
    QJsonParseError error;
    auto            context = QJsonDocument::fromJson(rest, &error);
    if (error.error == QJsonParseError::GarbageAtEnd) context = QJsonDocument::fromJson(rest.first(error.offset), &error);
    QJsonObject data;
    for (const auto q : QJsonDocument::fromJson(context["queryData"_L1].toString().toUtf8())["queries"_L1].toArray())
        if (q["queryKey"_L1][0] == "workshop_browse"_L1) data = q["state"_L1]["data"_L1].toObject();
    if (data.isEmpty()) throw changed;

    QHash<QString, QString> authors;
    for (const auto p : data["creator_player_link_details"_L1].toArray())
        authors[p["public_data"_L1]["steamid"_L1].toString()] = p["public_data"_L1]["persona_name"_L1].toString();
    static const QHash<QString, QString> types { { u"Scene"_s, u"scene"_s }, { u"Video"_s, u"video"_s }, { u"Web"_s, u"web"_s } };
    const auto str = [](const QJsonValue& v) { return v.toVariant().toString(); };
    const auto num = [](const QJsonValue& v) { return v.toVariant().toLongLong(); };
    Page page { {}, int(num(data["total_pages"_L1])), int(num(data["total_count"_L1])) };
    for (const auto r : data["results"_L1].toArray()) {
        const auto id = str(r["publishedfileid"_L1]);
        if (id.isEmpty()) throw changed;
        QString    type, rating = u"Everyone"_s;
        QJsonArray tags;
        for (const auto entry : r["tags"_L1].toArray()) {
            const auto t = entry["tag"_L1].toString();
            if (types.contains(t)) type = types[t];
            else if (t == u"Everyone" || t == u"Questionable" || t == u"Mature") rating = t;
            else if (t != u"Wallpaper") tags << t;
        }
        const auto title = str(r["title"_L1]);
        page.items << QJsonObject {
            { u"id"_s, id }, { u"title"_s, title.isEmpty() ? id : title }, { u"type"_s, type }, { u"rating"_s, rating },
            { u"tags"_s, tags }, { u"preview"_s, str(r["preview_url"_L1]) }, { u"animated"_s, true }, { u"remote"_s, true },
            { u"author"_s, authors.value(str(r["creator"_L1])) }, { u"size"_s, num(r["file_size"_L1]) },
            { u"subs"_s, num(r["lifetime_subscriptions"_L1]) }, { u"stars"_s, num(r["star_rating"_L1]) },
            { u"description"_s, str(r["short_description"_L1]) }, { u"origin"_s, u"Workshop"_s }, { u"problem"_s, QString() },
        };
    }
    return page;
}

/// The 64-bit Steam API library that many Linux games ship.
static QByteArray steamApi() {
    namespace fs = std::filesystem;
    std::error_code ec;
    for (const auto& root : steamLibraries())
        for (fs::recursive_directory_iterator it((root + u"/steamapps/common"_s).toStdString(),
                                                 fs::directory_options::skip_permission_denied, ec), end;
             it != end; it.increment(ec)) {
            if (it.depth() >= 4) it.disable_recursion_pending();
            if (it->path().filename() != "libsteam_api.so") continue;
            QFile f(it->path());
            if (! f.open(QIODevice::ReadOnly)) continue;
            const auto data = f.readAll();
            if (data.size() > 4 && data[4] == 2 && data.contains("SteamAPI_SteamUGC_v")) return f.fileName().toUtf8();
        }
    return {};
}

int steam(const QByteArray& action, quint64 wid) {
    const auto fail = [](const char* text, int code = 0) {
        std::fprintf(stderr, "ERROR %d %s\n", code, text);
        return 1;
    };
    const auto path = steamApi();
    if (path.isEmpty()) return fail(QT_TRANSLATE_NOOP("L", "The Steam API was not found. Do it from the Steam page instead."));
    qputenv("SteamAppId", APPID.toLatin1());
    qputenv("SteamGameId", APPID.toLatin1());
    void* lib = dlopen(path.constData(), RTLD_NOW);
    if (! lib) return fail(QT_TRANSLATE_NOOP("L", "The Steam API could not be opened."));

    using P         = void*;
    const auto find = [&]<class F>(const char* name, F*& f) { return (f = reinterpret_cast<F*>(dlsym(lib, name))) != nullptr; };
    const auto interface = [&](const char* name) -> P { // the version depends on the game it came with
        for (int v = 99; v > 0; --v)
            if (P (*get)(); find(qPrintable(QString::asprintf("SteamAPI_%s_v%03d", name, v)), get)) return get();
        return nullptr;
    };
    bool (*init)(), (*loggedOn)(P), (*completed)(P, quint64, bool*), (*result)(P, quint64, P, int, int, bool*),
        (*download)(P, quint64, bool);
    void (*shutdown)();
    quint64 (*subscribe)(P, quint64), (*unsubscribe)(P, quint64);
    quint32 (*state)(P, quint64);
    if (! find("SteamAPI_InitSafe", init) || ! find("SteamAPI_Shutdown", shutdown) ||
        ! find("SteamAPI_ISteamUser_BLoggedOn", loggedOn) || ! find("SteamAPI_ISteamUtils_IsAPICallCompleted", completed) ||
        ! find("SteamAPI_ISteamUtils_GetAPICallResult", result) || ! find("SteamAPI_ISteamUGC_DownloadItem", download) ||
        ! find("SteamAPI_ISteamUGC_SubscribeItem", subscribe) || ! find("SteamAPI_ISteamUGC_UnsubscribeItem", unsubscribe) ||
        ! find("SteamAPI_ISteamUGC_GetItemState", state))
        return fail(QT_TRANSLATE_NOOP("L", "The Steam API that was found cannot do this."));
    if (! init()) return fail(QT_TRANSLATE_NOOP("L", "Open Steam and sign in first."));
    struct Close { void (*f)(); ~Close() { f(); } } close { shutdown };

    P user = interface("SteamUser"), ugc = interface("SteamUGC"), utils = interface("SteamUtils");
    if (! user || ! ugc || ! utils) return fail(QT_TRANSLATE_NOOP("L", "Steam is not responding."));
    if (! loggedOn(user)) return fail(QT_TRANSLATE_NOOP("L", "Steam is offline."));

    if (action == "subscribe" || action == "unsubscribe") {
        const bool on   = action == "subscribe";
        const auto call = (on ? subscribe : unsubscribe)(ugc, wid);
        bool       bad  = false;
        for (int i = 0; ! completed(utils, call, &bad); ++i) {
            if (i > 500) return fail(QT_TRANSLATE_NOOP("L", "Steam is not responding."));
            std::this_thread::sleep_for(std::chrono::milliseconds(50));
        }
        // RemoteStorage(Un)subscribePublishedFileResult_t (1313 and 1315): EResult + id, packed to 4 bytes.
        quint32 reply[3] {};
        if (! result(utils, call, reply, sizeof reply, on ? 1313 : 1315, &bad) || bad || reply[0] != 1)
            return fail(on ? QT_TRANSLATE_NOOP("L", "Steam did not accept the subscription.")
                           : QT_TRANSLATE_NOOP("L", "Steam did not cancel the subscription."), int(reply[0]));
        if (on) download(ugc, wid, true);
    }
    std::printf("state %u\n", state(ugc, wid));
    return 0;
}
} // namespace workshop
