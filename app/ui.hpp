// What QML sees: `backend` (library, screens, settings) and `explorer` (Workshop).
#pragma once
#include "workshop.hpp"

#include <QElapsedTimer>
#include <QFileSystemWatcher>
#include <QNetworkAccessManager>
#include <QSet>
#include <QTimer>

#include <functional>

class Backend : public QObject {
    Q_OBJECT
    // Long lists travel as JSON: QML copies a whole QVariantList again for every element it reads.
    Q_PROPERTY(QString items READ items NOTIFY itemsChanged)
    Q_PROPERTY(QVariantList screens READ screens NOTIFY screensChanged)
    Q_PROPERTY(QVariantMap settings READ settings NOTIFY settingsChanged)
    Q_PROPERTY(QStringList favorites READ favorites NOTIFY favoritesChanged)
    Q_PROPERTY(QVariantMap ui READ ui NOTIFY uiChanged)
    Q_PROPERTY(bool hasLibrary READ hasLibrary CONSTANT)
    Q_PROPERTY(bool hasBattery READ hasBattery CONSTANT)
public:
    explicit Backend(Core& core);
    ~Backend() override;

    Core&        core;
    QString      items() const;
    QVariantList screens() const { return m_screens.toVariantList(); }
    QVariantMap  settings() const { return core.settings().toVariantMap(); }
    QStringList  favorites() const { return core.favorites(); }
    QVariantMap  ui() const { return core.ui().toVariantMap(); }
    bool         hasBattery() const;
    bool         hasLibrary() const { return ! core.library.isEmpty(); }
    void         attempt(const std::function<void()>& action, const QString& done = {});

public Q_SLOTS:
    void         refresh();
    void         rescan();
    void         apply(const QList<int>& screens, const QString& wid);
    void         restore(const QList<int>& screens);
    void         rotate(const QList<int>& screens, bool on);
    void         toggleFavorite(const QString& wid);
    void         setSetting(const QString& key, const QVariant& value);
    void         setUi(const QString& key, const QJsonValue& value);
    void         resetSettings();
    QVariantMap  options(const QString& wid) const;
    void         setOptions(const QString& wid, const QVariantMap& changes); // null removes an option
    QVariantList properties(const QString& wid) const { return core.properties(wid); }
    void         setWallpaperProperty(const QString& wid, const QString& key, const QVariant& value);
    void         resetOptions(const QString& wid);
    void         pause(bool on);
    bool         paused() const;
    void         openFolder(const QString& wid);
    void         openWorkshop(const QString& wid);
    void         openConfigFolder();

Q_SIGNALS:
    void itemsChanged();
    void screensChanged();
    void settingsChanged();
    void favoritesChanged();
    void uiChanged();
    void languageChanged(const QString& language);
    void message(const QString& text, bool error);

private:
    QJsonArray         m_screens;
    QFileSystemWatcher m_watcher;
    QTimer             m_reload, m_save;
};

class Explorer : public QObject {
    Q_OBJECT
    Q_PROPERTY(QString items READ items NOTIFY itemsChanged)
    Q_PROPERTY(int total READ total NOTIFY changed)
    Q_PROPERTY(bool busy READ busy NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
    Q_PROPERTY(bool partial READ partial NOTIFY changed) // Steam was needed to see everything
    Q_PROPERTY(QStringList pending READ pending NOTIFY pendingChanged)
    Q_PROPERTY(QStringList removing READ removing NOTIFY pendingChanged)
public:
    explicit Explorer(Backend& backend);
    ~Explorer() override;

    QString     items() const { return m_json; }
    int         total() const { return m_total; }
    bool        busy() const { return m_waiting > 0; }
    QString     error() const { return m_error; }
    bool        partial() const { return m_partial; }
    QStringList pending() const { return m_pending.keys(); }
    QStringList removing() const { return m_removing.keys(); }

public Q_SLOTS:
    void    search(const QString& text, const QString& sort, const QString& tag, const QStringList& excluded);
    void    more();
    QString thumb(const QString& wid, const QString& source);
    void    download(const QString& wid);
    void    remove(const QString& wid);
    void    clearThumbs();

Q_SIGNALS:
    void changed();
    void itemsChanged();
    void pendingChanged();
    void thumbReady(const QString& wid, const QString& path);

private:
    struct Wanted {
        QString wid, source, path;
    };
    void publish();
    void loadThumbs();
    void received(int last, const QList<workshop::Page>& pages);
    void steam(const QString& action, const QString& argument, const std::function<void(QString, QByteArray)>& done);
    void check();

    Backend&               m_backend;
    QNetworkAccessManager  m_net;
    std::optional<workshop::Query> m_query;
    bool                   m_viaSteam = false, m_partial = false;
    QList<QJsonObject>     m_items;
    QString                m_json = u"[]"_s, m_error;
    int                    m_total = 0, m_pages = 1, m_loaded = 0, m_turn = 0, m_waiting = 0, m_active = 0;
    QList<Wanted>          m_wanted;
    QSet<QString>          m_asked;
    QMap<QString, QElapsedTimer> m_pending, m_removing; // what Steam is downloading or deleting
    QTimer                 m_poll;
};
