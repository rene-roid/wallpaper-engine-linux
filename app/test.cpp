// ninja -C build/app test-wel && build/app/test-wel
#undef NDEBUG
#include "workshop.hpp"

#include <QDir>
#include <QGuiApplication>
#include <QJsonDocument>
#include <QTemporaryDir>

#include <cassert>

int main(int argc, char** argv) {
    qputenv("QT_QPA_PLATFORM", "offscreen");
    QGuiApplication app(argc, argv);
    QTemporaryDir   tmp;
    const auto      lib = tmp.path(), ws = lib + u"/steamapps/workshop/content/431960/"_s,
               we = lib + u"/steamapps/common/wallpaper_engine/"_s;

    const auto put = [](const QString& path, const QByteArray& data = {}) {
        QDir().mkpath(QFileInfo(path).path());
        QFile f(path);
        assert(f.open(QIODevice::WriteOnly));
        f.write(data);
    };
    const auto add = [&](const QString& id, const QByteArray& json, const QString& file = {}) {
        put(ws + id + u"/project.json"_s, "\xef\xbb\xbf" + json);
        if (! file.isEmpty()) put(ws + id + u'/' + file);
    };
    add(u"1"_s, R"({"title":"b","type":"Video","file":"100% #1?.mp4"})", u"100% #1?.mp4"_s);
    add(u"2"_s, R"({"title":"a","type":"scene","file":"scene.json"})", u"scene.pkg"_s);
    add(u"3"_s, R"({"dependency":"2","preset":{"x":1,"y":null}})");
    add(u"4"_s, R"({"dependency":"99","preset":{}})");
    add(u"5"_s, R"({"type":"application","file":"a.exe"})", u"a.exe"_s);
    add(u"6"_s, R"({"category":"Asset","file":"assets.json"})", u"assets.json"_s);
    add(u"7"_s, R"({"type":"video","file":"missing.mp4"})");
    QMap<QString, QJsonObject> items;
    for (const auto& i : scan(lib)) items[i["id"_L1].toString()] = i;
    assert(items.size() == 6 && ! items.contains(u"6"_s));
    for (const auto& id : { u"1"_s, u"2"_s, u"3"_s }) assert(items[id]["problem"_L1].toString().isEmpty());
    for (const auto& id : { u"4"_s, u"5"_s, u"7"_s }) assert(! items[id]["problem"_L1].toString().isEmpty());
    assert(items[u"3"_s]["type"_L1] == "scene"_L1 && items[u"3"_s]["preset"_L1] == QJsonObject({ { u"x"_s, 1 } }));
    assert(items[u"3"_s]["file"_L1] == ws + u"2/scene.json"_s);
    const auto video = items[u"1"_s]["file"_L1].toString();
    assert(QUrl(fileUrl(video)).toLocalFile() == video);

    put(we + u"config.json"_s, R"({"steamuser":{"general":{"user":{"fps":60,"playbackfocus":"run","playbackmaximized":"run",
        "playbackfullscreen":"pause"},"browser":{"explore":{"favorites":[2]}}}}})");
    auto [settings, favorites] = importWeConfig(lib);
    assert(settings == QJsonObject({ { u"Fps"_s, 60 }, { u"PauseMode"_s, 5 } }) && favorites == QStringList { u"2"_s });
    put(we + u"config.json"_s, "{broken");
    assert(importWeConfig(lib).first.isEmpty() && importWeConfig(lib).second.isEmpty());
    assert(cleanText(u"<b>Hello&nbsp;</b>\u3164x"_s, {}) == u"Hello x");

    const QByteArray data = R"({"queries":[{"queryKey":["other"],"state":{}},{"queryKey":["workshop_browse",{}],"state":{"data":{
        "total_pages":2,"total_count":31,"creator_player_link_details":[{"public_data":{"steamid":"7","persona_name":"Ana"}}],
        "results":[{"publishedfileid":"10","title":"T","creator":"7","preview_url":"https://x/","file_size":"5",
        "tags":[{"tag":"Video"},{"tag":"Anime"},{"tag":"Mature"},{"tag":"Wallpaper"}]},{"publishedfileid":"11"}]}}}]})";
    const QJsonObject context { { u"queryData"_s, QString::fromUtf8(data) } };
    const auto page = workshop::parse("<script>{\"renderContext\":" + QJsonDocument(context).toJson() + "}</script>");
    assert(page.pages == 2 && page.total == 31 && page.items.size() == 2);
    const auto& first = page.items[0];
    assert(first["type"_L1] == "video"_L1 && first["rating"_L1] == "Mature"_L1 && first["author"_L1] == "Ana"_L1);
    assert(first["tags"_L1] == QJsonArray { u"Anime"_s } && first["size"_L1].toInt() == 5);
    try {
        workshop::parse("<html>something else</html>");
        assert(! "should have thrown");
    } catch (const Fail&) {
    }
    const auto url = workshop::browseUrl({ u"a&b+c%"_s, u"week"_s, {}, { u"Mature"_s } }, 3).toEncoded();
    assert(url.contains("searchtext=a%26b%2Bc%25") && url.contains("=Application") && url.contains("=Mature") && url.contains("p=3"));
    assert(url.contains("browsesort=trend") && url.contains("days=7"));
    puts("ok");
}
