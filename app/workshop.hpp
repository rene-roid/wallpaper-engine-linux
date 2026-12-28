// Steam Workshop: search through the public page, subscribe through the running Steam client.
#pragma once
#include "core.hpp"

namespace workshop
{
struct Page {
    QList<QJsonObject> items;
    int                pages = 0, total = 0;
};
QUrl browseUrl(const QString& text, const QString& sort, const QString& tag, const QStringList& excluded, int page);
/// Reads the data Steam's own page draws its results from.
Page parse(const QByteArray& html);

/// Runs in its own short process (`wallpaper-engine-linux --steam subscribe|unsubscribe ID`): Steam shows
/// Wallpaper Engine as running for as long as the API is loaded.
/// Failures go to stderr as "ERROR code text", with the text still untranslated.
int steam(const QByteArray& action, quint64 wid);
} // namespace workshop
