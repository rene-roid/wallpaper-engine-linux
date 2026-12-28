#include "ui.hpp"
#include "workshop.hpp"

#include <QCommandLineParser>
#include <QGuiApplication>
#include <QIcon>
#include <QQmlApplicationEngine>
#include <QQmlContext>
#include <QQuickStyle>
#include <QQuickWindow>
#include <QTextStream>
#include <QTranslator>

static int commandLine(QCommandLineParser& args) {
    QTextStream out(stdout), err(stderr);
    Core        core;
    if (core.library.isEmpty()) {
        err << "Wallpaper Engine was not found in any Steam library.\n";
        return 1;
    }
    if (args.isSet(u"list"_s))
        for (const auto& i : core.items) {
            const auto type = i["type"_L1].toString(), problem = i["problem"_L1].toString();
            out << i["id"_L1].toString().leftJustified(24) << (type.isEmpty() ? u"-"_s : type).leftJustified(7)
                << i["title"_L1].toString() << (problem.isEmpty() ? QString() : u"  ["_s + problem + u']') << '\n';
        }
    try {
        const auto       name = args.value(u"screen"_s);
        QList<int>       ids;
        QList<QJsonValue> screens;
        for (const auto s : plasma::screens())
            if (name.isEmpty() || s["name"_L1] == name) {
                screens << s;
                ids << s["screen"_L1].toInt();
            }
        if (ids.isEmpty()) throw Fail { L::tr("There is no screen called %1.").arg(name) };
        if (args.isSet(u"restore"_s)) core.restore(ids);
        if (args.isSet(u"set"_s)) core.apply(ids, args.value(u"set"_s));
        if (args.isSet(u"screens"_s))
            for (const auto& s : std::as_const(screens)) {
                const auto  id   = s["id"_L1].toString();
                const auto* item = core.find(id);
                out << s["name"_L1].toString().leftJustified(12)
                    << (id.isEmpty() ? s["plugin"_L1].toString() : id).leftJustified(14)
                    << (item ? (*item)["title"_L1].toString() : id) << '\n';
            }
    } catch (const Fail& f) {
        out.flush();
        err << f.text << '\n';
        return 1;
    }
    return 0;
}

int main(int argc, char** argv) {
    if (argc == 4 && qstrcmp(argv[1], "--steam") == 0) return workshop::steam(argv[2], QByteArray(argv[3]).toULongLong());

    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_MATERIAL_VARIANT")) qputenv("QT_QUICK_CONTROLS_MATERIAL_VARIANT", "Dense");
    QGuiApplication app(argc, argv);
    app.setApplicationName(u"wallpaper-engine-linux"_s);
    app.setApplicationDisplayName(u"Wallpaper Engine"_s);
    app.setDesktopFileName(u"wallpaper-engine-linux"_s);

    QCommandLineParser args;
    args.setApplicationDescription(u"Wallpaper Engine library for KDE Plasma 6. Opens the window when run without options."_s);
    args.addOptions({ { u"list"_s, u"list the installed wallpapers"_s },
                      { u"screens"_s, u"show which wallpaper each screen has"_s },
                      { u"set"_s, u"set a wallpaper"_s, u"ID"_s },
                      { u"restore"_s, u"bring back the original Plasma wallpaper"_s },
                      { u"screen"_s, u"DP-1, HDMI-A-1… (default: all)"_s, u"NAME"_s } });
    args.addHelpOption();
    args.process(app);
    for (const auto& o : { u"list"_s, u"screens"_s, u"set"_s, u"restore"_s })
        if (args.isSet(o)) return commandLine(args);

    QQuickStyle::setStyle(u"Material"_s);
    // The default mode rasterises every glyph large: Chinese or Japanese titles stutter for 0.3 s.
    QQuickWindow::setTextRenderType(QQuickWindow::NativeTextRendering);
    app.setWindowIcon(QIcon::fromTheme(u"wallpaper-engine-linux"_s, QIcon::fromTheme(u"preferences-desktop-wallpaper"_s)));

    try {
        Core                  core;
        Backend               backend(core);
        Explorer              explorer(backend);
        QQmlApplicationEngine engine; // destroyed before the objects it uses
        engine.rootContext()->setContextProperty(u"backend"_s, &backend);
        engine.rootContext()->setContextProperty(u"explorer"_s, &explorer);
        QTranslator translator;
        const auto  translate = [&](const QString& language) {
            app.removeTranslator(&translator);
            if (translator.load(u":/i18n/"_s + language)) app.installTranslator(&translator);
            engine.retranslate();
        };
        if (const auto language = core.ui()["language"_L1].toString(); language != u"en") {
            translate(language);
            core.rescan(); // its problem texts are translated
        }
        QObject::connect(&backend, &Backend::languageChanged, &engine, translate);
        engine.loadFromModule("Wel", "Main");
        if (engine.rootObjects().isEmpty()) return 1;
        QObject::connect(&app, &QGuiApplication::focusWindowChanged, &backend, [&](QWindow* w) { if (w) backend.refresh(); });
        return app.exec();
    } catch (const Fail& f) {
        qCritical().noquote() << f.text;
        return 1;
    }
}
