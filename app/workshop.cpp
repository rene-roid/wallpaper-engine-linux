#include "workshop.hpp"

#include <QFile>
#include <QHash>
#include <QJsonDocument>
#include <QUrlQuery>

#include <chrono>
#include <cmath>
#include <cstdio>
#include <dlfcn.h>
#include <filesystem>
#include <memory>
#include <thread>

namespace workshop
{
namespace
{
struct Sort {
    QString web;
    int     steam; // EUGCQuery
    int     days = 0;
};

Sort sortOf(const Query& query) {
    static const QHash<QString, Sort> sorts {
        { u"relevance"_s, { u"textsearch"_s, 11 } }, { u"top"_s, { u"toprated"_s, 0 } },
        { u"week"_s, { u"trend"_s, 3, 7 } },         { u"month"_s, { u"trend"_s, 3, 30 } },
        { u"year"_s, { u"trend"_s, 3, 365 } },       { u"recent"_s, { u"mostrecent"_s, 1 } },
        { u"updated"_s, { u"lastupdated"_s, 19 } },  { u"subs"_s, { u"totaluniquesubscribers"_s, 12 } },
    };
    return sorts.value(query.sort, sorts[u"top"_s]);
}

// Never usable here: Windows programs, editor parts and presets of other wallpapers.
QStringList excludedTags(const Query& query) {
    return QStringList { u"Application"_s, u"Asset"_s, u"Preset"_s } + query.excluded;
}

/// Splits Steam's tags into the type, the rating and the rest.
QJsonObject makeItem(const QString& id, const QString& title, const QStringList& allTags) {
    static const QHash<QString, QString> types { { u"Scene"_s, u"scene"_s }, { u"Video"_s, u"video"_s }, { u"Web"_s, u"web"_s } };
    QString    type, rating = u"Everyone"_s;
    QJsonArray tags;
    for (const auto& t : allTags) {
        if (types.contains(t)) type = types[t];
        else if (t == u"Everyone" || t == u"Questionable" || t == u"Mature") rating = t;
        else if (t != u"Wallpaper") tags << t;
    }
    return { { u"id"_s, id }, { u"title"_s, title.isEmpty() ? id : title }, { u"type"_s, type }, { u"rating"_s, rating },
             { u"tags"_s, tags }, { u"animated"_s, true }, { u"remote"_s, true }, { u"origin"_s, u"Workshop"_s },
             { u"problem"_s, QString() } };
}
} // namespace

QUrl browseUrl(const Query& query, int page) {
    const auto [order, _, days] = sortOf(query);
    QUrlQuery  q { { u"appid"_s, APPID }, { u"section"_s, u"readytouseitems"_s }, { u"browsesort"_s, order },
                   { u"p"_s, QString::number(page) } };
    // QUrlQuery leaves '+' alone and the site would read it as a space.
    const auto add = [&](const QString& key, const QString& value) {
        q.addQueryItem(key, QString::fromLatin1(QUrl::toPercentEncoding(value)));
    };
    if (days) add(u"days"_s, QString::number(days));
    if (! query.text.isEmpty()) add(u"searchtext"_s, query.text);
    if (! query.tag.isEmpty()) add(u"requiredtags[]"_s, query.tag);
    for (const auto& t : excludedTags(query)) add(u"excludedtags[]"_s, t);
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
    const auto str = [](const QJsonValue& v) { return v.toVariant().toString(); };
    const auto num = [](const QJsonValue& v) { return v.toVariant().toLongLong(); };
    Page page { {}, int(num(data["total_pages"_L1])), int(num(data["total_count"_L1])) };
    for (const auto r : data["results"_L1].toArray()) {
        const auto id = str(r["publishedfileid"_L1]);
        if (id.isEmpty()) throw changed;
        QStringList tags;
        for (const auto entry : r["tags"_L1].toArray()) tags << entry["tag"_L1].toString();
        auto item              = makeItem(id, str(r["title"_L1]), tags);
        item[u"preview"_s]     = str(r["preview_url"_L1]);
        item[u"author"_s]      = authors.value(str(r["creator"_L1]));
        item[u"size"_s]        = num(r["file_size"_L1]);
        item[u"subs"_s]        = num(r["lifetime_subscriptions"_L1]);
        item[u"stars"_s]       = num(r["star_rating"_L1]);
        item[u"description"_s] = str(r["short_description"_L1]);
        page.items << item;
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

#pragma pack(push, 4) // as in Valve's headers for Linux
struct QueryCompleted { // SteamUGCQueryCompleted_t
    quint64 handle;
    qint32  result;
    quint32 returned, total;
    bool    cached;
    char    cursor[256];
};
struct Details { // SteamUGCDetails_t
    quint64 id;
    qint32  result, fileType;
    quint32 creatorApp, app;
    char    title[129], description[8000];
    quint64 owner;
    quint32 created, updated, added;
    qint32  visibility;
    bool    banned, accepted, tagsTruncated;
    char    tags[1025];
    quint64 file, preview;
    char    fileName[260];
    qint32  size, previewSize;
    char    url[256];
    quint32 up, down;
    float   score;
    quint32 children;
    quint64 totalSize;
};
#pragma pack(pop)

int steam(const QByteArray& action, const QByteArray& argument) {
    const quint64 wid = argument.toULongLong();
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

    const auto wait = [&](quint64 call) { // false on failure
        bool bad = false;
        for (int i = 0; ! completed(utils, call, &bad); ++i) {
            if (i > 1250) return false;
            std::this_thread::sleep_for(std::chrono::milliseconds(20));
        }
        return ! bad;
    };

    if (action == "search") {
        quint64 (*create)(P, int, int, quint32, quint32, quint32), (*send)(P, quint64);
        bool (*setText)(P, quint64, const char*), (*require)(P, quint64, const char*), (*exclude)(P, quint64, const char*),
            (*setDays)(P, quint64, quint32), (*details)(P, quint64, quint32, Details*),
            (*preview)(P, quint64, quint32, char*, quint32), (*statistic)(P, quint64, quint32, int, quint64*);
        if (! find("SteamAPI_ISteamUGC_CreateQueryAllUGCRequestPage", create) || ! find("SteamAPI_ISteamUGC_SendQueryUGCRequest", send) ||
            ! find("SteamAPI_ISteamUGC_SetSearchText", setText) || ! find("SteamAPI_ISteamUGC_AddRequiredTag", require) ||
            ! find("SteamAPI_ISteamUGC_AddExcludedTag", exclude) || ! find("SteamAPI_ISteamUGC_SetRankedByTrendDays", setDays) ||
            ! find("SteamAPI_ISteamUGC_GetQueryUGCResult", details) || ! find("SteamAPI_ISteamUGC_GetQueryUGCPreviewURL", preview) ||
            ! find("SteamAPI_ISteamUGC_GetQueryUGCStatistic", statistic))
            return fail(QT_TRANSLATE_NOOP("L", "The Steam API that was found cannot do this."));
        const auto  json = QJsonDocument::fromJson(argument).object();
        const Query query { json["text"_L1].toString(), json["sort"_L1].toString(), json["tag"_L1].toString(),
                            json["excluded"_L1].toVariant().toStringList() };
        const auto  sort = sortOf(query);
        const quint32 app = APPID.toUInt();
        QList<std::pair<quint64, quint64>> sent; // query, call
        for (int p = 0; p < STEAM_PAGES; ++p) {
            const auto q = create(ugc, sort.steam, 2 /* ready to use */, app, app, json["page"_L1].toInt(1) + p);
            if (! query.text.isEmpty()) setText(ugc, q, query.text.toUtf8());
            if (! query.tag.isEmpty()) require(ugc, q, query.tag.toUtf8());
            for (const auto& t : excludedTags(query)) exclude(ugc, q, t.toUtf8());
            if (sort.days) setDays(ugc, q, sort.days);
            sent.emplaceBack(q, send(ugc, q));
        }
        QJsonArray items;
        int        total = 0;
        for (const auto& [q, call] : sent) {
            QueryCompleted reply {};
            bool           bad = false;
            if (! wait(call) || ! result(utils, call, &reply, sizeof reply, 3401, &bad) || bad || reply.result != 1)
                return fail(QT_TRANSLATE_NOOP("L", "Steam did not answer the search."), reply.result);
            total = reply.total;
            for (quint32 i = 0; i < reply.returned; ++i) {
                auto    d     = std::make_unique<Details>();
                char    url[1024] {};
                quint64 subs = 0;
                if (! details(ugc, q, i, d.get()) || d->result != 1) continue;
                preview(ugc, q, i, url, sizeof url);
                statistic(ugc, q, i, 3 /* unique subscriptions */, &subs);
                auto item = makeItem(QString::number(d->id), QString::fromUtf8(d->title), QString::fromUtf8(d->tags).split(u',', Qt::SkipEmptyParts));
                item[u"preview"_s]     = QString::fromUtf8(url);
                item[u"author"_s]      = QString();
                item[u"size"_s]        = d->size;
                item[u"subs"_s]        = qint64(subs);
                item[u"stars"_s]       = d->up + d->down < 25 ? 0 : int(std::ceil(d->score * 5));
                item[u"description"_s] = QString::fromUtf8(d->description);
                items << item;
            }
        }
        const QJsonObject page { { u"total"_s, total }, { u"pages"_s, (total + 49) / 50 }, { u"items"_s, items } };
        std::printf("\n%s\n", QJsonDocument(page).toJson(QJsonDocument::Compact).constData());
        return 0;
    }
    if (action == "subscribe" || action == "unsubscribe") {
        const bool on   = action == "subscribe";
        const auto call = (on ? subscribe : unsubscribe)(ugc, wid);
        bool       bad  = false;
        if (! wait(call)) return fail(QT_TRANSLATE_NOOP("L", "Steam is not responding."));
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
