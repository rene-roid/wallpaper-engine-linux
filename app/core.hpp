// Reads the wallpapers Steam has downloaded and shows them through the Plasma plugin.
// Never writes to the Steam folder.
#pragma once
#include <QCoreApplication>
#include <QJsonArray>
#include <QJsonObject>
#include <QStringList>
#include <QUrl>
#include <QVariant>

using namespace Qt::StringLiterals;

inline const auto APPID  = u"431960"_s;
inline const auto PLUGIN = u"com.github.captsilver.wallpaperEngineKde"_s;

struct L {
    Q_DECLARE_TR_FUNCTIONS(L)
};

/// An error whose text can be shown to the user as is.
struct Fail {
    QString text;
};

const QJsonObject& defaults();   // plugin settings
const QJsonObject& uiDefaults(); // settings of this app
QJsonObject        readJson(const QString& path);
void               writeJson(const QString& path, const QJsonObject& data);
QString            fileUrl(const QString& path);
QString            cleanText(const QJsonValue& text, const QJsonObject& locale);
QStringList        steamLibraries();
QList<QJsonObject> scan(const QString& library);
/// Settings and favorites from the original Wallpaper Engine's config.json.
std::pair<QJsonObject, QStringList> importWeConfig(const QString& library);

namespace plasma
{
QVariantList call(const QString& service, const QString& path, const QString& iface,
                  const QString& method, const QVariantList& args = {});
QJsonArray   screens();
void         configure(const QList<int>& screens, const QJsonObject& values,
                       const QString& plugin = PLUGIN, bool onlyActive = false);
} // namespace plasma

class Core {
public:
    Core();

    QString            library; // empty when Wallpaper Engine is not installed
    QList<QJsonObject> items;
    QJsonObject        state;

    const QJsonObject* find(const QString& wid) const;
    const QJsonObject& need(const QString& wid) const; // throws Fail
    QString            workshopDir() const;
    QStringList        favorites() const;
    void               setFavorites(const QStringList&);
    QJsonObject        settings() const;
    QJsonObject        ui() const;
    void               setLanguage(const QString& language);
    void               save() const;
    void               rescan();

    void apply(const QList<int>& screens, const QString& wid);
    void restore(const QList<int>& screens);
    void rotate(const QList<int>& screens, bool on);
    /// Applies changed favorites or timing to the screens that are rotating.
    void updateRotation();
    /// Stops using a wallpaper that is about to be deleted.
    void forget(const QString& wid);

    // The plugin reads these from ~/.config/wekde/wallpaper/<id>.json
    QJsonObject  options(const QString& wid) const;
    void         setOptions(const QString& wid, const QJsonObject& changes);
    void         resetOptions(const QString& wid);
    QVariantList properties(const QString& wid) const;

private:
    void        backup(const QList<int>& screens);
    QJsonObject rawProperties(const QJsonObject& item, QByteArray* text = nullptr) const;
    QJsonObject m_locale;
};
