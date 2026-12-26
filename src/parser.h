#pragma once
#include <QJsonValue>
#include <QString>
#include <QVariantList>
#include <QVariantMap>

// Reads InnerTube (music.youtube.com) responses into plain maps for QML.
// Ported from Packages/InnerTube of RutaWave (MIT, Oleksii Kruhlyk).
//
// Item:   { kind: track|album|artist|playlist|podcast|episode|link, title, subtitle, thumb, ... }
// Watch:  { videoId, playlistId, params }   Browse: { browseId, params }
namespace Parser {

struct Result {
    QVariantMap data;
    QString error; // empty | "notAvailable" | "badResponse"
    static Result fail(const char *code) { return {{}, QString::fromLatin1(code)}; }
};

// Walks "a.b.0.c": names index objects, digits index arrays. Undefined when anything is missing.
QJsonValue at(const QJsonValue &value, const char *path);
QString text(const QJsonValue &value);
int parseDuration(const QString &text); // seconds, or -1
QString cleanupTitle(QString name);

QVariantMap item(const QJsonValue &block);

Result browse(const QJsonValue &json);
Result album(const QJsonValue &json);
Result artist(const QJsonValue &json);
Result playlist(const QJsonValue &json);
Result playlistMore(const QJsonValue &json);
Result podcast(const QJsonValue &json);
Result podcastMore(const QJsonValue &json);
Result library(const QJsonValue &json);
Result libraryMore(const QJsonValue &json);
Result guide(const QJsonValue &json);
Result later(const QJsonValue &json);
Result laterMore(const QJsonValue &json);
Result channels(const QJsonValue &json);
Result channelsMore(const QJsonValue &json);
Result history(const QJsonValue &json);
Result search(const QJsonValue &json);
Result suggestions(const QJsonValue &json);
Result watchNext(const QJsonValue &json);
Result lyrics(const QJsonValue &json);
Result timedLyrics(const QJsonValue &json);
Result charts(const QJsonValue &json);
Result accountMenu(const QJsonValue &json);
Result accountSwitcher(const QJsonValue &json);

} // namespace Parser
