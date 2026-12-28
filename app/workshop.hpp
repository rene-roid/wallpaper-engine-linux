// Steam Workshop: search through the public page, subscribe through the running Steam client.
#pragma once
#include "core.hpp"

namespace workshop
{
struct Page {
    QList<QJsonObject> items;
    int                pages = 0, total = 0;
};
struct Query {
    QString     text, sort, tag;
    QStringList excluded;
    bool        operator==(const Query&) const = default;
};
constexpr int STEAM_PAGES = 3; // pages that one `--steam search` brings
QUrl browseUrl(const Query& query, int page);
/// Reads the data Steam's own page draws its results from.
Page parse(const QByteArray& html);

/// Runs in its own short process (`wallpaper-engine-linux --steam ACTION ARGUMENT`): Steam shows
/// Wallpaper Engine as running for as long as the API is loaded.
/// Actions: subscribe ID, unsubscribe ID, state ID, search JSON (answers with JSON on the last line of stdout).
/// Failures go to stderr as "ERROR code text", with the text still untranslated.
int steam(const QByteArray& action, const QByteArray& argument);
} // namespace workshop
