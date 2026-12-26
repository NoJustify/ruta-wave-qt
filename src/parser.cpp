#include "parser.h"

#include <QJsonArray>
#include <QJsonObject>
#include <QRegularExpression>
#include <QSet>
#include <QUrl>
#include <QUrlQuery>
#include <algorithm>
#include <functional>

namespace Parser {

static bool has(const QJsonValue &v) { return !v.isUndefined() && !v.isNull(); }

QJsonValue at(const QJsonValue &value, const char *path)
{
    QJsonValue current = value;
    const char *start = path;
    while (*start) {
        const char *end = start;
        while (*end && *end != '.')
            ++end;
        const QLatin1StringView key(start, end - start);
        if (*start >= '0' && *start <= '9') {
            if (!current.isArray())
                return QJsonValue(QJsonValue::Undefined);
            const QJsonArray array = current.toArray();
            const int index = key.toInt();
            if (index >= array.size())
                return QJsonValue(QJsonValue::Undefined);
            current = array.at(index);
        } else {
            if (!current.isObject())
                return QJsonValue(QJsonValue::Undefined);
            current = current.toObject().value(key);
        }
        if (current.isUndefined())
            return current;
        start = *end ? end + 1 : end;
    }
    return current;
}

static QJsonArray arr(const QJsonValue &v, const char *path) { return at(v, path).toArray(); }
static QString str(const QJsonValue &v, const char *path) { return at(v, path).toString(); }

// First of `paths` that exists.
static QJsonValue firstOf(const QJsonValue &v, std::initializer_list<const char *> paths)
{
    for (const char *path : paths) {
        const QJsonValue found = at(v, path);
        if (has(found))
            return found;
    }
    return QJsonValue(QJsonValue::Undefined);
}

// `key` of the first array element that has it.
static QJsonValue firstIn(const QJsonArray &array, const char *path)
{
    for (const QJsonValue &element : array) {
        const QJsonValue found = at(element, path);
        if (has(found))
            return found;
    }
    return QJsonValue(QJsonValue::Undefined);
}

static QString runsText(const QJsonArray &runs)
{
    QString joined;
    for (const QJsonValue &run : runs)
        joined += str(run, "text");
    return joined;
}

QString text(const QJsonValue &value)
{
    const QString joined = runsText(arr(value, "runs"));
    return joined.isEmpty() ? str(value, "simpleText") : joined;
}

static QString thumbnailUrl(const QJsonValue &photo)
{
    const QJsonArray list = arr(photo, "thumbnails");
    if (list.isEmpty())
        return {};
    QString raw = str(list.last(), "url");
    if (raw.startsWith(QLatin1String("//")))
        raw.prepend(QLatin1String("https:"));
    const QUrl url(raw);
    if (url.scheme() != QLatin1String("https"))
        return {};
    const QString host = url.host().toLower();
    for (const char *allowed : {"ggpht.com", "googleusercontent.com", "ytimg.com", "gstatic.com"}) {
        const QLatin1String domain(allowed);
        if (host == domain || (host.endsWith(domain) && host.at(host.size() - domain.size() - 1) == QLatin1Char('.')))
            return raw;
    }
    return {};
}

// A cover sits in a musicThumbnailRenderer, or a croppedSquareThumbnailRenderer on generated mixes.
static QString cover(const QJsonValue &container)
{
    return thumbnailUrl(firstOf(container, {"musicThumbnailRenderer.thumbnail", "croppedSquareThumbnailRenderer.thumbnail"}));
}

static QString idOrEmpty(const QString &raw)
{
    static const QRegularExpression valid(QStringLiteral("^[A-Za-z0-9_-]{1,128}$"));
    return valid.match(raw).hasMatch() ? raw : QString();
}

static QString continuation(const QJsonValue &list, const QJsonArray &rows)
{
    for (const char *path : {"continuations.0.nextContinuationData.continuation", "continuations.0.nextRadioContinuationData.continuation"}) {
        const QString token = str(list, path);
        if (!token.isEmpty())
            return token;
    }
    return rows.isEmpty() ? QString()
                          : str(rows.last(), "continuationItemRenderer.continuationEndpoint.continuationCommand.token");
}

static QVariantMap browseTarget(const QJsonValue &endpoint)
{
    const QString id = str(endpoint, "browseId");
    if (id.isEmpty())
        return {};
    return {{QStringLiteral("browseId"), id}, {QStringLiteral("params"), str(endpoint, "params")}};
}

// Reads a watchEndpoint or a watchPlaylistEndpoint held by `parent`.
static QVariantMap watchTarget(const QJsonValue &parent)
{
    const QJsonValue endpoint = firstOf(parent, {"watchEndpoint", "watchPlaylistEndpoint"});
    const QString videoId = idOrEmpty(str(endpoint, "videoId"));
    const QString playlistId = idOrEmpty(str(endpoint, "playlistId"));
    if (videoId.isEmpty() && playlistId.isEmpty())
        return {};
    return {{QStringLiteral("videoId"), videoId}, {QStringLiteral("playlistId"), playlistId}, {QStringLiteral("params"), str(endpoint, "params")}};
}

static QString pageType(const QJsonValue &browse)
{
    return str(browse, "browseEndpointContextSupportedConfigs.browseEndpointContextMusicConfig.pageType");
}

struct Destination {
    QString kind; // empty when the endpoint leads nowhere the app can open
    QString id;
    QString params;
    QString playlistId;
    bool isVideo = false;
};

static QString episodeVideoId(const QString &browseId)
{
    return browseId.startsWith(QLatin1String("MPED")) ? idOrEmpty(browseId.mid(4)) : QString();
}

static Destination destination(const QJsonValue &endpoint)
{
    const QJsonValue browse = at(endpoint, "browseEndpoint");
    const QString id = str(browse, "browseId");
    if (!id.isEmpty()) {
        const QString type = pageType(browse);
        if (type == QLatin1String("MUSIC_PAGE_TYPE_ALBUM"))
            return {QStringLiteral("album"), id, str(browse, "params"), {}, false};
        if (type == QLatin1String("MUSIC_PAGE_TYPE_ARTIST"))
            return {QStringLiteral("artist"), id, {}, {}, false};
        // A library artist (MPLA + channel id) opens the public artist page.
        if (type == QLatin1String("MUSIC_PAGE_TYPE_LIBRARY_ARTIST") && id.startsWith(QLatin1String("MPLAUC")))
            return {QStringLiteral("artist"), id.mid(4), {}, {}, false};
        if (type == QLatin1String("MUSIC_PAGE_TYPE_PLAYLIST"))
            return {QStringLiteral("playlist"), id, {}, {}, false};
        if (type == QLatin1String("MUSIC_PAGE_TYPE_PODCAST_SHOW_DETAIL_PAGE"))
            return {QStringLiteral("podcast"), id, {}, {}, false};
        if (type == QLatin1String("MUSIC_PAGE_TYPE_NON_MUSIC_AUDIO_TRACK_PAGE")) {
            const QString videoId = episodeVideoId(id);
            if (!videoId.isEmpty())
                return {QStringLiteral("episode"), videoId, {}, {}, false};
        }
        return {};
    }
    const QJsonValue watch = at(endpoint, "watchEndpoint");
    const QString videoId = idOrEmpty(str(watch, "videoId"));
    if (!videoId.isEmpty()) {
        const QString type = str(watch, "watchEndpointMusicSupportedConfigs.watchEndpointMusicConfig.musicVideoType");
        const QString playlistId = idOrEmpty(str(watch, "playlistId"));
        if (type.isEmpty() || type == QLatin1String("MUSIC_VIDEO_TYPE_ATV") || type == QLatin1String("MUSIC_VIDEO_TYPE_OFFICIAL_SOURCE_MUSIC"))
            return {QStringLiteral("track"), videoId, {}, playlistId, false};
        if (type == QLatin1String("MUSIC_VIDEO_TYPE_OMV") || type == QLatin1String("MUSIC_VIDEO_TYPE_UGC"))
            return {QStringLiteral("track"), videoId, {}, playlistId, true};
        if (type == QLatin1String("MUSIC_VIDEO_TYPE_PODCAST_EPISODE"))
            return {QStringLiteral("episode"), videoId, {}, {}, false};
        return {};
    }
    const QString playlistId = str(endpoint, "watchPlaylistEndpoint.playlistId");
    if (!playlistId.isEmpty())
        return {QStringLiteral("playlist"), playlistId, {}, {}, false};
    return {};
}

static QVariantMap ref(const QString &name, const QString &browseId)
{
    return {{QStringLiteral("name"), name}, {QStringLiteral("browseId"), browseId}};
}

static void readRefs(const QJsonArray &runs, QVariantList &artists, QVariantMap &album)
{
    for (const QJsonValue &run : runs) {
        const QJsonValue browse = at(run, "navigationEndpoint.browseEndpoint");
        const QString id = str(browse, "browseId");
        const QString name = str(run, "text");
        if (id.isEmpty() || name.isEmpty())
            continue;
        const QString type = pageType(browse);
        if (type == QLatin1String("MUSIC_PAGE_TYPE_ARTIST")
            || (type == QLatin1String("MUSIC_PAGE_TYPE_USER_CHANNEL") && id.startsWith(QLatin1String("UC"))))
            artists.append(ref(name, id));
        else if (type == QLatin1String("MUSIC_PAGE_TYPE_ALBUM") && album.isEmpty())
            album = ref(name, id);
    }
}

int parseDuration(const QString &text)
{
    static const QRegularExpression pattern(QStringLiteral("^\\d{1,4}(:\\d{2}){1,2}$"));
    if (!pattern.match(text).hasMatch())
        return -1;
    int total = 0;
    for (const QString &part : text.split(QLatin1Char(':')))
        total = total * 60 + part.toInt();
    return total;
}

static QString durationText(const QJsonArray &runs)
{
    QString found;
    for (const QJsonValue &run : runs) {
        const QString value = str(run, "text");
        if (parseDuration(value) >= 0)
            found = value;
    }
    return found;
}

static bool isExplicit(const QJsonValue &renderer)
{
    for (const char *key : {"badges", "subtitleBadges"}) {
        for (const QJsonValue &badge : arr(renderer, key)) {
            if (str(badge, "musicInlineBadgeRenderer.icon.iconType") == QLatin1String("MUSIC_EXPLICIT_BADGE"))
                return true;
        }
    }
    return false;
}

static QString ratingName(const QString &status)
{
    return status == QLatin1String("LIKE") || status == QLatin1String("DISLIKE") || status == QLatin1String("INDIFFERENT") ? status : QString();
}

struct BuildArgs {
    QString title;
    QJsonArray subtitleRuns;
    QString subtitle;
    QJsonArray durationRuns;
    QString thumb;
    QVariantMap play;
    QJsonValue subscribe = QJsonValue(QJsonValue::Undefined);
};

static QVariantMap build(const Destination &to, const BuildArgs &args, const QJsonValue &renderer)
{
    if (to.kind.isEmpty() || args.title.isEmpty())
        return {};
    QVariantList artists;
    QVariantMap album;
    readRefs(args.subtitleRuns, artists, album);
    QVariantMap out{
        {QStringLiteral("kind"), to.kind},
        {QStringLiteral("title"), args.title},
        {QStringLiteral("subtitle"), args.subtitle.isEmpty() ? runsText(args.subtitleRuns) : args.subtitle},
        {QStringLiteral("thumb"), args.thumb},
        {QStringLiteral("explicit"), isExplicit(renderer)},
    };
    const bool available = str(renderer, "musicItemRendererDisplayPolicy") != QLatin1String("MUSIC_ITEM_RENDERER_DISPLAY_POLICY_GREY_OUT");

    const QJsonValue rank = at(renderer, "customIndexColumn.musicCustomIndexColumnRenderer");
    bool isNumber = false;
    const int position = text(at(rank, "text")).toInt(&isNumber);
    if (isNumber) {
        out[QStringLiteral("rank")] = position;
        const QString icon = str(rank, "icon.iconType");
        out[QStringLiteral("trend")] = icon == QLatin1String("ARROW_DROP_UP") ? 1 : icon == QLatin1String("ARROW_DROP_DOWN") ? -1 : 0;
    }

    if (to.kind == QLatin1String("track")) {
        QJsonArray runs = args.subtitleRuns;
        for (const QJsonValue &run : args.durationRuns)
            runs.append(run);
        out[QStringLiteral("videoId")] = to.id;
        out[QStringLiteral("playlistId")] = to.playlistId;
        out[QStringLiteral("artists")] = artists;
        out[QStringLiteral("album")] = album;
        out[QStringLiteral("duration")] = durationText(runs);
        out[QStringLiteral("isVideo")] = to.isVideo;
        out[QStringLiteral("available")] = available;
        out[QStringLiteral("rating")] = ratingName(firstIn(arr(renderer, "menu.menuRenderer.topLevelButtons"), "likeButtonRenderer.likeStatus").toString());
        return out;
    }
    if (to.kind == QLatin1String("episode")) {
        static const QRegularExpression edges(QStringLiteral("^[ \\x{2022}]+|[ \\x{2022}]+$"));
        const QJsonValue progress = at(renderer, "playbackProgress.musicPlaybackProgressRenderer");
        out[QStringLiteral("videoId")] = to.id;
        out[QStringLiteral("playlistId")] = QString();
        out[QStringLiteral("artists")] = artists;
        out[QStringLiteral("description")] = text(at(renderer, "description"));
        out[QStringLiteral("duration")] = text(at(progress, "durationText")).remove(edges);
        out[QStringLiteral("isVideo")] = true;
        out[QStringLiteral("available")] = available;
        const QJsonValue played = at(progress, "playbackProgressPercentage");
        if (played.isDouble())
            out[QStringLiteral("played")] = int(std::clamp(played.toDouble(), 0.0, 100.0));
        return out;
    }
    out[QStringLiteral("browseId")] = to.id;
    if (to.kind == QLatin1String("artist")) {
        if (has(args.subscribe)) {
            out[QStringLiteral("subscribed")] = at(args.subscribe, "subscribed").toBool();
            out[QStringLiteral("channelId")] = idOrEmpty(str(args.subscribe, "channelId"));
        }
        return out;
    }
    out[QStringLiteral("params")] = to.params;
    out[QStringLiteral("artists")] = artists;
    out[QStringLiteral("play")] = args.play;
    return out;
}

static QVariantMap twoRow(const QJsonValue &r)
{
    const QJsonValue endpoint = firstOf(r, {"navigationEndpoint", "title.runs.0.navigationEndpoint"});
    BuildArgs args;
    args.play = watchTarget(at(r, "thumbnailOverlay.musicItemThumbnailOverlayRenderer.content.musicPlayButtonRenderer.playNavigationEndpoint"));
    // A signed-in mix card has an empty overlay: its own endpoint is the play target.
    if (args.play.isEmpty() && has(at(endpoint, "watchPlaylistEndpoint")))
        args.play = watchTarget(endpoint);
    args.title = text(at(r, "title"));
    args.subtitleRuns = arr(r, "subtitle.runs");
    args.thumb = cover(at(r, "thumbnailRenderer"));
    return build(destination(endpoint), args, r);
}

static QList<QJsonValue> flexColumns(const QJsonValue &r)
{
    QList<QJsonValue> columns;
    for (const QJsonValue &column : arr(r, "flexColumns")) {
        const QJsonValue value = at(column, "musicResponsiveListItemFlexColumnRenderer.text");
        if (has(value))
            columns.append(value);
    }
    return columns;
}

static QVariantMap listRow(const QJsonValue &r)
{
    const QList<QJsonValue> columns = flexColumns(r);
    if (columns.isEmpty())
        return {};
    // Only the item's own endpoints decide its kind. Menus hold unrelated artist and album endpoints.
    QJsonValue own = at(r, "navigationEndpoint");
    if (!has(own))
        own = at(columns.first(), "runs.0.navigationEndpoint");
    if (!has(own))
        own = at(r, "overlay.musicItemThumbnailOverlayRenderer.content.musicPlayButtonRenderer.playNavigationEndpoint");
    Destination to;
    if (has(own)) {
        to = destination(own);
    } else {
        const QString videoId = idOrEmpty(str(r, "playlistItemData.videoId"));
        if (!videoId.isEmpty())
            to = {QStringLiteral("track"), videoId, {}, {}, false};
    }
    BuildArgs args;
    args.title = text(columns.first());
    QStringList details;
    for (qsizetype i = 1; i < columns.size(); ++i) {
        for (const QJsonValue &run : arr(columns.at(i), "runs"))
            args.subtitleRuns.append(run);
        const QString value = text(columns.at(i));
        if (!value.isEmpty())
            details.append(value);
    }
    args.subtitle = details.join(QStringLiteral(" • "));
    for (const QJsonValue &column : arr(r, "fixedColumns")) {
        for (const QJsonValue &run : arr(column, "musicResponsiveListItemFixedColumnRenderer.text.runs"))
            args.durationRuns.append(run);
    }
    args.thumb = cover(at(r, "thumbnail"));
    return build(to, args, r);
}

static QVariantMap linkButton(const QJsonValue &r)
{
    const QString title = text(at(r, "buttonText"));
    const QVariantMap target = browseTarget(at(r, "clickCommand.browseEndpoint"));
    if (title.isEmpty() || target.isEmpty())
        return {};
    QVariantMap out{{QStringLiteral("kind"), QStringLiteral("link")}, {QStringLiteral("title"), title}, {QStringLiteral("target"), target}};
    const QJsonValue stripe = at(r, "solid.leftStripeColor");
    if (stripe.isDouble())
        out[QStringLiteral("stripe")] = QStringLiteral("#%1").arg(quint32(qint64(stripe.toDouble())) & 0xFFFFFF, 6, 16, QLatin1Char('0'));
    return out;
}

QVariantMap item(const QJsonValue &block)
{
    QJsonValue r = at(block, "musicTwoRowItemRenderer");
    if (has(r))
        return twoRow(r);
    r = at(block, "musicResponsiveListItemRenderer");
    if (has(r))
        return listRow(r);
    r = at(block, "musicNavigationButtonRenderer");
    if (has(r))
        return linkButton(r);
    r = at(block, "musicMultiRowListItemRenderer");
    if (has(r)) {
        // A show-page episode row: the whole row taps to play.
        BuildArgs args;
        args.title = text(at(r, "title"));
        args.subtitleRuns = arr(r, "subtitle.runs");
        args.thumb = cover(at(r, "thumbnail"));
        return build(destination(firstOf(r, {"onTap", "title.runs.0.navigationEndpoint"})), args, r);
    }
    return {};
}

using RowParser = std::function<QVariantMap(const QJsonValue &)>;

static QVariantList rowsOf(const QJsonArray &blocks, const RowParser &parse)
{
    QVariantList out;
    for (const QJsonValue &block : blocks) {
        const QVariantMap parsed = parse(block);
        if (!parsed.isEmpty())
            out.append(parsed);
    }
    return out;
}

static RowParser only(const char *kind)
{
    return [wanted = QString::fromLatin1(kind)](const QJsonValue &block) {
        const QVariantMap parsed = item(block);
        return parsed.value(QStringLiteral("kind")).toString() == wanted ? parsed : QVariantMap();
    };
}

static QVariantMap playlistRow(const QJsonValue &block)
{
    QVariantMap row = only("track")(block);
    if (!row.isEmpty())
        row[QStringLiteral("setVideoId")] = str(block, "musicResponsiveListItemRenderer.playlistItemData.playlistSetVideoId");
    return row;
}

static QVariantMap page(const QJsonArray &rows, const QJsonValue &list, const RowParser &parse)
{
    return {{QStringLiteral("items"), rowsOf(rows, parse)}, {QStringLiteral("more"), continuation(list, rows)}};
}

static QVariantMap section(const QJsonValue &block)
{
    QVariantMap shelf;
    QJsonArray contents;
    QJsonValue r = at(block, "musicCarouselShelfRenderer");
    if (has(r)) {
        contents = arr(r, "contents");
        const QJsonValue header = at(r, "header.musicCarouselShelfBasicHeaderRenderer");
        QVariantMap more = browseTarget(at(header, "moreContentButton.buttonRenderer.navigationEndpoint.browseEndpoint"));
        if (more.isEmpty())
            more = browseTarget(at(header, "title.runs.0.navigationEndpoint.browseEndpoint"));
        const bool isRows = !contents.isEmpty() && has(at(contents.first(), "musicResponsiveListItemRenderer"));
        shelf = {{QStringLiteral("title"), text(at(header, "title"))}, {QStringLiteral("strapline"), text(at(header, "strapline"))},
                 {QStringLiteral("target"), more}, {QStringLiteral("layout"), isRows ? QStringLiteral("rows") : QStringLiteral("cards")}};
    } else if (has(r = at(block, "gridRenderer"))) {
        contents = arr(r, "items");
        shelf = {{QStringLiteral("title"), text(at(r, "header.gridHeaderRenderer.title"))}, {QStringLiteral("strapline"), QString()},
                 {QStringLiteral("target"), QVariantMap()}, {QStringLiteral("layout"), QStringLiteral("grid")}};
    } else if (has(r = at(block, "musicShelfRenderer"))) {
        contents = arr(r, "contents");
        QVariantMap more = browseTarget(at(r, "bottomEndpoint.browseEndpoint"));
        if (more.isEmpty())
            more = browseTarget(at(r, "title.runs.0.navigationEndpoint.browseEndpoint"));
        shelf = {{QStringLiteral("title"), text(at(r, "title"))}, {QStringLiteral("strapline"), QString()},
                 {QStringLiteral("target"), more}, {QStringLiteral("layout"), QStringLiteral("list")}};
    } else {
        return {};
    }
    const QVariantList items = rowsOf(contents, item);
    if (items.isEmpty())
        return {};
    shelf[QStringLiteral("items")] = items;
    return shelf;
}

static QVariantList chips(const QJsonValue &cloud)
{
    QVariantList out;
    for (const QJsonValue &block : arr(cloud, "chips")) {
        const QJsonValue chip = at(block, "chipCloudChipRenderer");
        const QString title = text(at(chip, "text"));
        if (title.isEmpty())
            continue;
        const QJsonValue endpoint = at(chip, "navigationEndpoint");
        out.append(QVariantMap{
            {QStringLiteral("title"), title},
            {QStringLiteral("target"), browseTarget(at(endpoint, "browseEndpoint"))},
            {QStringLiteral("search"), str(endpoint, "searchEndpoint.params")},
            {QStringLiteral("watch"), watchTarget(at(endpoint, "queueUpdateCommand.fetchContentsCommand"))},
            {QStringLiteral("selected"), at(chip, "isSelected").toBool()},
        });
    }
    return out;
}

static QJsonValue sectionList(const QJsonValue &json)
{
    return firstOf(json, {"continuationContents.sectionListContinuation",
                          "contents.singleColumnBrowseResultsRenderer.tabs.0.tabRenderer.content.sectionListRenderer",
                          "contents.sectionListRenderer"});
}

Result browse(const QJsonValue &json)
{
    const QJsonValue list = sectionList(json);
    if (!has(list))
        return Result::fail("badResponse");
    const QJsonArray contents = arr(list, "contents");
    QVariantMap out{
        {QStringLiteral("title"), text(at(json, "header.musicHeaderRenderer.title"))},
        {QStringLiteral("chips"), chips(at(list, "header.chipCloudRenderer"))},
        {QStringLiteral("shelves"), rowsOf(contents, section)},
        {QStringLiteral("more"), continuation(list, contents)},
        {QStringLiteral("about"), text(at(firstIn(contents, "musicDescriptionShelfRenderer"), "description"))},
    };
    return {out, {}};
}

static QJsonValue twoColumnFirst(const QJsonValue &json)
{
    return at(json, "contents.twoColumnBrowseResultsRenderer.tabs.0.tabRenderer.content.sectionListRenderer.contents.0");
}

static QJsonValue twoColumnHeader(const QJsonValue &json)
{
    return firstOf(twoColumnFirst(json), {"musicResponsiveHeaderRenderer",
                                          "musicEditablePlaylistDetailHeaderRenderer.header.musicResponsiveHeaderRenderer"});
}

static QJsonValue twoColumnSections(const QJsonValue &json)
{
    return at(json, "contents.twoColumnBrowseResultsRenderer.secondaryContents.sectionListRenderer");
}

static QVariantMap pageHeader(const QJsonValue &h)
{
    const QString title = text(at(h, "title"));
    if (title.isEmpty())
        return {};
    const QJsonArray buttons = arr(h, "buttons");
    QVariantMap play, shuffle, radio;
    bool saved = false;
    for (const QJsonValue &button : buttons) {
        if (play.isEmpty())
            play = watchTarget(at(button, "musicPlayButtonRenderer.playNavigationEndpoint"));
        saved = saved || (str(button, "toggleButtonRenderer.defaultIcon.iconType") == QLatin1String("BOOKMARK_BORDER")
                          && at(button, "toggleButtonRenderer.isToggled").toBool());
        for (const QJsonValue &entry : arr(button, "menuRenderer.items")) {
            const QJsonValue nav = at(entry, "menuNavigationItemRenderer");
            const QString icon = str(nav, "icon.iconType");
            if (icon == QLatin1String("MUSIC_SHUFFLE") && shuffle.isEmpty())
                shuffle = watchTarget(at(nav, "navigationEndpoint"));
            else if (icon == QLatin1String("MIX") && radio.isEmpty())
                radio = watchTarget(at(nav, "navigationEndpoint"));
        }
    }
    QVariantList artists;
    QVariantMap album;
    readRefs(arr(h, "straplineTextOne.runs"), artists, album);
    if (artists.isEmpty()) {
        const QJsonValue owner = at(h, "facepile.avatarStackViewModel");
        const QString name = str(owner, "text.content");
        if (!name.isEmpty())
            artists.append(ref(name, str(owner, "rendererContext.commandContext.onTap.innertubeCommand.browseEndpoint.browseId")));
    }
    return {
        {QStringLiteral("title"), title},
        {QStringLiteral("subtitle"), text(at(h, "subtitle"))},
        {QStringLiteral("secondSubtitle"), text(at(h, "secondSubtitle"))},
        {QStringLiteral("description"), text(at(h, "description.musicDescriptionShelfRenderer.description"))},
        {QStringLiteral("thumb"), cover(at(h, "thumbnail"))},
        {QStringLiteral("artists"), artists},
        {QStringLiteral("play"), play},
        {QStringLiteral("shuffle"), shuffle},
        {QStringLiteral("radio"), radio},
        {QStringLiteral("explicit"), isExplicit(h)},
        {QStringLiteral("saved"), saved},
    };
}

Result album(const QJsonValue &json)
{
    if (!has(at(json, "contents")))
        return Result::fail("notAvailable");
    const QVariantMap header = pageHeader(twoColumnHeader(json));
    if (header.isEmpty())
        return Result::fail("badResponse");
    const QJsonArray sections = arr(twoColumnSections(json), "contents");
    QJsonArray others;
    for (const QJsonValue &block : sections) {
        if (!has(at(block, "musicShelfRenderer")))
            others.append(block);
    }
    const QVariantList tracks = rowsOf(firstIn(sections, "musicShelfRenderer.contents").toArray(), [](const QJsonValue &row) {
        QVariantMap track = only("track")(row);
        if (!track.isEmpty())
            track[QStringLiteral("number")] = text(at(row, "musicResponsiveListItemRenderer.index")).toInt();
        return track;
    });
    return {{{QStringLiteral("header"), header},
             {QStringLiteral("playlistId"), header.value(QStringLiteral("play")).toMap().value(QStringLiteral("playlistId"))},
             {QStringLiteral("items"), tracks},
             {QStringLiteral("more"), QString()},
             {QStringLiteral("shelves"), rowsOf(others, section)}},
            {}};
}

Result artist(const QJsonValue &json)
{
    if (!has(at(json, "contents")))
        return Result::fail("notAvailable");
    const QJsonValue header = firstOf(json, {"header.musicImmersiveHeaderRenderer", "header.musicVisualHeaderRenderer"});
    const QString name = text(at(header, "title"));
    const QJsonValue list = sectionList(json);
    if (name.isEmpty() || !has(list))
        return Result::fail("badResponse");
    const QJsonValue subscribe = at(header, "subscriptionButton.subscribeButtonRenderer");
    const QJsonArray blocks = arr(list, "contents");
    const QJsonValue about = firstIn(blocks, "musicDescriptionShelfRenderer");
    QString description = text(at(about, "description"));
    if (description.isEmpty())
        description = text(at(header, "description"));
    return {{{QStringLiteral("name"), name},
             {QStringLiteral("thumb"), thumbnailUrl(at(header, "thumbnail.musicThumbnailRenderer.thumbnail"))},
             {QStringLiteral("subscribers"), text(at(subscribe, "longSubscriberCountText"))},
             {QStringLiteral("canSubscribe"), has(subscribe)},
             {QStringLiteral("subscribed"), at(subscribe, "subscribed").toBool()},
             {QStringLiteral("channelId"), idOrEmpty(str(subscribe, "channelId"))},
             {QStringLiteral("shuffle"), watchTarget(at(header, "playButton.buttonRenderer.navigationEndpoint"))},
             {QStringLiteral("radio"), watchTarget(at(header, "startRadioButton.buttonRenderer.navigationEndpoint"))},
             {QStringLiteral("shelves"), rowsOf(blocks, section)},
             {QStringLiteral("description"), description},
             {QStringLiteral("views"), text(at(about, "subheader"))}},
            {}};
}

Result playlist(const QJsonValue &json)
{
    if (!has(at(json, "contents")))
        return Result::fail("notAvailable");
    QVariantMap header;
    QJsonArray blocks;
    QString sectionsMore;
    const QJsonValue responsive = twoColumnHeader(json);
    if (has(responsive)) {
        header = pageHeader(responsive);
        const QJsonValue sections = twoColumnSections(json);
        blocks = arr(sections, "contents");
        sectionsMore = continuation(sections, blocks);
    } else {
        // The single-column page: an artist's Top songs or Videos.
        const QString title = text(at(json, "header.musicHeaderRenderer.title"));
        if (!title.isEmpty())
            header = {{QStringLiteral("title"), title}};
        blocks = arr(sectionList(json), "contents");
    }
    if (header.isEmpty())
        return Result::fail("badResponse");
    const QJsonValue shelf = firstIn(blocks, "musicPlaylistShelfRenderer");
    const QJsonValue editable = at(twoColumnFirst(json), "musicEditablePlaylistDetailHeaderRenderer");
    QVariantMap out = page(arr(shelf, "contents"), shelf, playlistRow);
    out[QStringLiteral("header")] = header;
    out[QStringLiteral("sectionsMore")] = sectionsMore;
    out[QStringLiteral("owned")] = has(editable);
    out[QStringLiteral("privacy")] = str(editable, "editHeader.musicPlaylistEditHeaderRenderer.privacy");
    return {out, {}};
}

static Result appended(const QJsonValue &json, const RowParser &parse)
{
    const QJsonValue rows = firstIn(arr(json, "onResponseReceivedActions"), "appendContinuationItemsAction.continuationItems");
    if (!rows.isArray())
        return Result::fail("badResponse");
    return {page(rows.toArray(), {}, parse), {}};
}

static Result shelfMore(const QJsonValue &json, const RowParser &parse)
{
    const QJsonValue shelf = at(json, "continuationContents.musicShelfContinuation");
    if (!has(shelf))
        return Result::fail("badResponse");
    return {page(arr(shelf, "contents"), shelf, parse), {}};
}

Result playlistMore(const QJsonValue &json) { return appended(json, playlistRow); }

Result podcast(const QJsonValue &json)
{
    if (!has(at(json, "contents")))
        return Result::fail("notAvailable");
    const QJsonValue renderer = twoColumnHeader(json);
    QVariantMap header = pageHeader(renderer);
    if (header.isEmpty())
        return Result::fail("badResponse");
    const QString author = text(at(renderer, "straplineTextOne"));
    const QString authorId = str(renderer, "straplineTextOne.runs.0.navigationEndpoint.browseEndpoint.browseId");
    header[QStringLiteral("artists")] = author.isEmpty()
        ? QVariantList() : QVariantList{ref(author, authorId.startsWith(QLatin1String("UC")) ? authorId : QString())};
    QString playlistId;
    for (const QJsonValue &button : arr(renderer, "buttons")) {
        for (const QJsonValue &entry : arr(button, "menuRenderer.items")) {
            if (playlistId.isEmpty())
                playlistId = idOrEmpty(str(entry, "toggleMenuServiceItemRenderer.toggledServiceEndpoint.likeEndpoint.target.playlistId"));
        }
    }
    const QJsonValue shelf = firstIn(arr(twoColumnSections(json), "contents"), "musicShelfRenderer");
    QVariantMap out = page(arr(shelf, "contents"), shelf, only("episode"));
    out[QStringLiteral("header")] = header;
    out[QStringLiteral("playlistId")] = playlistId;
    return {out, {}};
}

Result podcastMore(const QJsonValue &json) { return shelfMore(json, only("episode")); }

// A library list holds music only; "New episodes" (VLRDPN) would open as an empty playlist.
static QVariantMap libraryItem(const QJsonValue &block)
{
    const QVariantMap parsed = item(block);
    if (parsed.value(QStringLiteral("kind")) == QLatin1String("episode") || parsed.value(QStringLiteral("browseId")) == QLatin1String("VLRDPN"))
        return {};
    return parsed;
}

Result library(const QJsonValue &json)
{
    const QJsonValue list = sectionList(json);
    if (!has(list))
        return Result::fail("badResponse");
    QVariantMap out{{QStringLiteral("items"), QVariantList()}, {QStringLiteral("more"), QString()}};
    // The grid or shelf sits in an itemSectionRenderer, or directly in the section list.
    for (const QJsonValue &block : arr(list, "contents")) {
        const QJsonValue wrapped = at(block, "itemSectionRenderer.contents.0");
        const QJsonValue inner = has(wrapped) ? wrapped : block;
        const QJsonValue grid = at(inner, "gridRenderer");
        const QJsonValue shelf = at(inner, "musicShelfRenderer");
        if (has(grid)) {
            out = page(arr(grid, "items"), grid, libraryItem);
            break;
        }
        if (has(shelf)) {
            out = page(arr(shelf, "contents"), shelf, libraryItem);
            break;
        }
    }
    QVariantList sorts;
    for (const QJsonValue &end : arr(list, "header.musicSideAlignedItemRenderer.endItems")) {
        const QJsonValue button = at(end, "musicSortFilterButtonRenderer");
        // Every option carries a check icon, so the button title is what names the current order.
        const QString current = text(at(button, "title"));
        for (const QJsonValue &option : arr(button, "menu.musicMultiSelectMenuRenderer.options")) {
            const QJsonValue entry = at(option, "musicMultiSelectMenuItemRenderer");
            const QString title = text(at(entry, "title"));
            const QString token = firstIn(arr(entry, "selectedCommand.commandExecutorCommand.commands"),
                                          "browseSectionListReloadEndpoint.continuation.reloadContinuationData.continuation").toString();
            if (!title.isEmpty() && !token.isEmpty())
                sorts.append(QVariantMap{{QStringLiteral("title"), title}, {QStringLiteral("token"), token}, {QStringLiteral("selected"), title == current}});
        }
    }
    out[QStringLiteral("sorts")] = sorts;
    return {out, {}};
}

Result libraryMore(const QJsonValue &json)
{
    const QJsonValue grid = at(json, "continuationContents.gridContinuation");
    if (has(grid))
        return {page(arr(grid, "items"), grid, libraryItem), {}};
    return shelfMore(json, libraryItem);
}

static void collect(const QJsonValue &node, const QString &key, QList<QJsonValue> &out, bool descendIntoMatch)
{
    if (node.isObject()) {
        const QJsonObject object = node.toObject(); // keys come sorted, so the order is stable
        for (auto it = object.begin(); it != object.end(); ++it) {
            if (it.key() == key) {
                out.append(it.value());
                if (!descendIntoMatch)
                    continue;
            }
            collect(it.value(), key, out, descendIntoMatch);
        }
    } else if (node.isArray()) {
        for (const QJsonValue &element : node.toArray())
            collect(element, key, out, descendIntoMatch);
    }
}

Result guide(const QJsonValue &json)
{
    QList<QJsonValue> entries;
    collect(json, QStringLiteral("guideEntryRenderer"), entries, false);
    QVariantList out;
    for (const QJsonValue &entry : std::as_const(entries)) {
        const QString id = str(entry, "navigationEndpoint.browseEndpoint.browseId");
        const QString title = text(at(entry, "formattedTitle"));
        if (!id.startsWith(QLatin1String("VL")) || id == QLatin1String("VLSE") || title.isEmpty())
            continue;
        out.append(QVariantMap{{QStringLiteral("kind"), QStringLiteral("playlist")}, {QStringLiteral("browseId"), id}, {QStringLiteral("title"), title},
                               {QStringLiteral("subtitle"), QString()}, {QStringLiteral("thumb"), thumbnailUrl(at(entry, "thumbnail"))}});
    }
    return {{{QStringLiteral("items"), out}}, {}};
}

Result later(const QJsonValue &json)
{
    if (!has(at(json, "contents")))
        return Result::fail("notAvailable");
    QJsonArray blocks = arr(twoColumnSections(json), "contents");
    if (blocks.isEmpty())
        blocks = arr(sectionList(json), "contents");
    const QJsonValue shelf = firstIn(blocks, "musicPlaylistShelfRenderer");
    return {page(arr(shelf, "contents"), shelf, only("episode")), {}};
}

Result laterMore(const QJsonValue &json) { return appended(json, only("episode")); }

// A subscribed podcast channel row.
static QVariantMap channelRow(const QJsonValue &block)
{
    const QJsonValue r = at(block, "musicResponsiveListItemRenderer");
    const QJsonValue browse = at(r, "navigationEndpoint.browseEndpoint");
    const QString id = str(browse, "browseId");
    const QList<QJsonValue> columns = flexColumns(r);
    if (pageType(browse) != QLatin1String("MUSIC_PAGE_TYPE_USER_CHANNEL") || !id.startsWith(QLatin1String("UC")) || columns.isEmpty())
        return {};
    QStringList details;
    for (qsizetype i = 1; i < columns.size(); ++i) {
        if (const QString value = text(columns.at(i)); !value.isEmpty())
            details.append(value);
    }
    return {{QStringLiteral("kind"), QStringLiteral("artist")}, {QStringLiteral("browseId"), id}, {QStringLiteral("title"), text(columns.first())},
            {QStringLiteral("subtitle"), details.join(QStringLiteral(" • "))}, {QStringLiteral("thumb"), cover(at(r, "thumbnail"))}};
}

Result channels(const QJsonValue &json)
{
    const QJsonValue list = sectionList(json);
    if (!has(list))
        return Result::fail("badResponse");
    const QJsonArray blocks = arr(list, "contents");
    QJsonValue shelf = firstIn(blocks, "itemSectionRenderer.contents.0.musicShelfRenderer");
    if (!has(shelf))
        shelf = firstIn(blocks, "musicShelfRenderer");
    return {page(arr(shelf, "contents"), shelf, channelRow), {}};
}

Result channelsMore(const QJsonValue &json) { return shelfMore(json, channelRow); }

Result history(const QJsonValue &json)
{
    const QJsonValue list = sectionList(json);
    if (!has(list))
        return Result::fail("badResponse");
    QVariantList days;
    for (const QJsonValue &block : arr(list, "contents")) {
        const QJsonValue shelf = at(block, "musicShelfRenderer");
        if (!has(shelf))
            continue;
        const QVariantList entries = rowsOf(arr(shelf, "contents"), [](const QJsonValue &row) {
            QVariantMap track = only("track")(row);
            if (track.isEmpty())
                return track;
            // Found by icon, never by the localized label.
            for (const QJsonValue &entry : arr(row, "musicResponsiveListItemRenderer.menu.menuRenderer.items")) {
                const QJsonValue service = at(entry, "menuServiceItemRenderer");
                if (str(service, "icon.iconType") == QLatin1String("REMOVE_FROM_HISTORY"))
                    track[QStringLiteral("feedbackToken")] = str(service, "serviceEndpoint.feedbackEndpoint.feedbackToken");
            }
            return track;
        });
        if (!entries.isEmpty())
            days.append(QVariantMap{{QStringLiteral("title"), text(at(shelf, "title"))}, {QStringLiteral("items"), entries}});
    }
    return {{{QStringLiteral("days"), days}}, {}};
}

static QVariantMap correction(const QJsonValue &block)
{
    const QJsonValue r = firstOf(block, {"showingResultsForRenderer", "didYouMeanRenderer"});
    const QString corrected = str(r, "correctedQueryEndpoint.searchEndpoint.query");
    const QString original = str(r, "originalQueryEndpoint.searchEndpoint.query");
    if (corrected.isEmpty() || original.isEmpty())
        return {};
    return {{QStringLiteral("corrected"), corrected}, {QStringLiteral("original"), original},
            {QStringLiteral("params"), str(r, "originalQueryEndpoint.searchEndpoint.params")}};
}

Result search(const QJsonValue &json)
{
    const QJsonValue paged = at(json, "continuationContents.musicShelfContinuation");
    if (has(paged))
        return {page(arr(paged, "contents"), paged, item), {}};
    const QJsonValue list = at(json, "contents.tabbedSearchResultsRenderer.tabs.0.tabRenderer.content.sectionListRenderer");
    if (!has(list))
        return Result::fail("badResponse");
    const QJsonArray sections = arr(list, "contents");
    const bool hasCard = has(firstIn(sections, "musicCardShelfRenderer"));
    QJsonArray blocks;
    QVariantMap top;
    QString more;
    for (qsizetype i = 0; i < sections.size(); ++i) {
        const QJsonValue section = sections.at(i);
        const QJsonValue card = at(section, "musicCardShelfRenderer");
        const QJsonValue shelf = at(section, "musicShelfRenderer");
        if (has(card)) {
            if (top.isEmpty()) {
                BuildArgs args;
                args.title = text(at(card, "title"));
                args.subtitleRuns = arr(card, "subtitle.runs");
                args.thumb = cover(at(card, "thumbnail"));
                args.subscribe = firstIn(arr(card, "buttons"), "subscribeButtonRenderer");
                top = build(destination(at(card, "onTap")), args, card);
            }
        } else if (has(shelf)) {
            QJsonArray contents = arr(shelf, "contents");
            // Without a card the best match comes alone in an untitled first shelf; filtered shelves have a title.
            if (i == 0 && !hasCard && !has(at(shelf, "title")) && !contents.isEmpty()) {
                const QVariantMap first = item(contents.first());
                if (!first.isEmpty()) {
                    top = first;
                    contents.removeFirst();
                }
            }
            for (const QJsonValue &block : std::as_const(contents))
                blocks.append(block);
            if (more.isEmpty())
                more = continuation(shelf, contents);
        } else {
            for (const QJsonValue &block : arr(section, "itemSectionRenderer.contents"))
                blocks.append(block);
        }
    }
    QVariantMap corrected;
    for (const QJsonValue &block : std::as_const(blocks)) {
        if (corrected.isEmpty())
            corrected = correction(block);
    }
    QVariantList filters;
    for (const QVariant &chip : chips(at(list, "header.chipCloudRenderer"))) {
        // Filter field 11 = profiles: user channels have no page here.
        const QString params = chip.toMap().value(QStringLiteral("search")).toString();
        if (!params.isEmpty() && !params.startsWith(QLatin1String("EgWKAQJY")))
            filters.append(chip);
    }
    return {{{QStringLiteral("chips"), filters}, {QStringLiteral("top"), top}, {QStringLiteral("items"), rowsOf(blocks, item)},
             {QStringLiteral("more"), more}, {QStringLiteral("correction"), corrected}},
            {}};
}

Result suggestions(const QJsonValue &json)
{
    QVariantList queries, items, recent;
    const auto queryOf = [](const QJsonValue &r) {
        const QString query = str(r, "navigationEndpoint.searchEndpoint.query");
        return query.isEmpty() ? text(at(r, "suggestion")) : query;
    };
    for (const QJsonValue &section : arr(json, "contents")) {
        for (const QJsonValue &block : arr(section, "searchSuggestionsSectionRenderer.contents")) {
            const QJsonValue suggestion = at(block, "searchSuggestionRenderer");
            const QJsonValue past = at(block, "historySuggestionRenderer");
            if (has(suggestion)) {
                if (const QString query = queryOf(suggestion); !query.isEmpty())
                    queries.append(query);
            } else if (has(past)) {
                if (const QString query = queryOf(past); !query.isEmpty())
                    recent.append(query);
            } else if (const QVariantMap parsed = item(block); !parsed.isEmpty()) {
                items.append(parsed);
            }
        }
    }
    return {{{QStringLiteral("queries"), queries}, {QStringLiteral("items"), items}, {QStringLiteral("recent"), recent}}, {}};
}

static QVariantMap queueSong(const QJsonValue &r)
{
    const Destination to = destination(at(r, "navigationEndpoint"));
    const QString title = text(at(r, "title"));
    if (has(at(r, "unplayableText")) || title.isEmpty() || to.kind != QLatin1String("track"))
        return {};
    QVariantList artists;
    QVariantMap album;
    readRefs(arr(r, "longBylineText.runs"), artists, album);
    return {{QStringLiteral("kind"), QStringLiteral("track")}, {QStringLiteral("videoId"), to.id}, {QStringLiteral("playlistId"), to.playlistId},
            {QStringLiteral("title"), title}, {QStringLiteral("subtitle"), text(at(r, "longBylineText"))}, {QStringLiteral("artists"), artists},
            {QStringLiteral("album"), album}, {QStringLiteral("duration"), durationText(arr(r, "lengthText.runs"))},
            {QStringLiteral("thumb"), thumbnailUrl(at(r, "thumbnail"))}, {QStringLiteral("explicit"), isExplicit(r)},
            {QStringLiteral("isVideo"), to.isVideo}, {QStringLiteral("available"), true}, {QStringLiteral("selected"), at(r, "selected").toBool()}};
}

static QVariantMap queueRow(const QJsonValue &block)
{
    return queueSong(firstOf(block, {"playlistPanelVideoRenderer", "playlistPanelVideoWrapperRenderer.primaryRenderer.playlistPanelVideoRenderer"}));
}

Result watchNext(const QJsonValue &json)
{
    const QJsonValue continued = at(json, "continuationContents.playlistPanelContinuation");
    if (has(continued))
        return {page(arr(continued, "contents"), continued, queueRow), {}};
    const QJsonArray tabs = arr(json, "contents.singleColumnMusicWatchNextResultsRenderer.tabbedRenderer.watchNextTabbedResultsRenderer.tabs");
    const QJsonValue queue = tabs.isEmpty() ? QJsonValue() : at(tabs.first(), "tabRenderer.content.musicQueueRenderer");
    const QJsonValue panel = at(queue, "content.playlistPanelRenderer");
    if (!has(panel))
        return Result::fail("badResponse");
    // Tabs are keyed on the page type, never on the localized title. A disabled tab keeps its endpoint and is `unselectable`.
    QString lyricsId, relatedId;
    for (const QJsonValue &tab : tabs) {
        const QJsonValue browse = at(tab, "tabRenderer.endpoint.browseEndpoint");
        const QString type = pageType(browse);
        if (type == QLatin1String("MUSIC_PAGE_TYPE_TRACK_LYRICS") && !at(tab, "tabRenderer.unselectable").toBool())
            lyricsId = str(browse, "browseId");
        else if (type == QLatin1String("MUSIC_PAGE_TYPE_TRACK_RELATED"))
            relatedId = str(browse, "browseId");
    }
    const QString served = str(json, "currentVideoEndpoint.watchEndpoint.videoId");
    QString rating;
    for (const QJsonValue &action : arr(json, "playerOverlays.playerOverlayRenderer.actions")) {
        // Only the overlay that targets the served video counts.
        if (!served.isEmpty() && str(action, "likeButtonRenderer.target.videoId") == served)
            rating = ratingName(str(action, "likeButtonRenderer.likeStatus"));
    }
    QVariantMap out = page(arr(panel, "contents"), panel, queueRow);
    out[QStringLiteral("chips")] = chips(at(queue, "subHeaderChipCloud.chipCloudRenderer"));
    out[QStringLiteral("playingFrom")] = text(at(queue, "header.musicQueueHeaderRenderer.subtitle"));
    out[QStringLiteral("playlistId")] = str(panel, "playlistId");
    out[QStringLiteral("lyricsId")] = lyricsId;
    out[QStringLiteral("relatedId")] = relatedId;
    out[QStringLiteral("rating")] = rating;
    out[QStringLiteral("videoId")] = served;
    return {out, {}};
}

Result lyrics(const QJsonValue &json)
{
    const QJsonValue shelf = at(json, "contents.sectionListRenderer.contents.0.musicDescriptionShelfRenderer");
    QString body = text(at(shelf, "description"));
    if (!body.isEmpty())
        return {{{QStringLiteral("text"), body.replace(QLatin1String("\r\n"), QLatin1String("\n"))}, {QStringLiteral("source"), text(at(shelf, "footer"))}}, {}};
    return Result::fail(has(at(json, "contents.messageRenderer")) ? "notAvailable" : "badResponse");
}

// Spreads a line's duration over its words, weighted by character count.
static QVariantList estimateWords(const QString &line, double start, double end)
{
    static const QRegularExpression space(QStringLiteral("\\s+"));
    const QStringList tokens = line.split(space, Qt::SkipEmptyParts);
    qsizetype total = 0, consumed = 0;
    for (const QString &token : tokens)
        total += token.size();
    QVariantList words;
    for (const QString &token : tokens) {
        const double from = start + (end - start) * double(consumed) / double(total);
        consumed += token.size();
        words.append(QVariantMap{{QStringLiteral("text"), token}, {QStringLiteral("start"), from},
                                 {QStringLiteral("end"), start + (end - start) * double(consumed) / double(total)}});
    }
    return words;
}

Result timedLyrics(const QJsonValue &json)
{
    const QJsonValue model = at(json, "contents.elementRenderer.newElement.type.componentType.model");
    const QJsonValue data = at(model, "timedLyricsModel.lyricsData");
    if (!has(data))
        return Result::fail(has(at(model, "musicMessageModel")) ? "notAvailable" : "badResponse");
    struct Cue {
        QString text;
        double start;
        double end;
    };
    QList<Cue> cues;
    for (const QJsonValue &raw : arr(data, "timedLyricsData")) {
        if (!has(at(raw, "cueRange")))
            return Result::fail("notAvailable"); // lines without times
        bool ok = false;
        const int start = str(raw, "cueRange.startTimeMilliseconds").toInt(&ok);
        if (!ok || start < 0)
            return Result::fail("badResponse");
        const int end = str(raw, "cueRange.endTimeMilliseconds").toInt(&ok);
        const QString line = str(raw, "lyricLine").trimmed();
        if (!line.isEmpty())
            cues.append({line, start / 1000.0, ok ? end / 1000.0 : -1});
    }
    if (cues.isEmpty())
        return Result::fail("notAvailable");
    std::stable_sort(cues.begin(), cues.end(), [](const Cue &a, const Cue &b) { return a.start < b.start; });
    QVariantList lines;
    for (qsizetype i = 0; i < cues.size(); ++i) {
        const Cue &cue = cues.at(i);
        const double next = i + 1 < cues.size() ? cues.at(i + 1).start : -1;
        double end = cue.end > cue.start ? cue.end : next;
        if (next >= 0 && end > next)
            end = next;
        lines.append(QVariantMap{{QStringLiteral("text"), cue.text}, {QStringLiteral("start"), cue.start}, {QStringLiteral("end"), end},
                                 {QStringLiteral("words"), end > cue.start ? estimateWords(cue.text, cue.start, end) : QVariantList()}});
    }
    return {{{QStringLiteral("lines"), lines}, {QStringLiteral("source"), str(data, "sourceMessage")}}, {}};
}

Result charts(const QJsonValue &json)
{
    Result result = browse(json);
    if (!result.error.isEmpty())
        return result;
    // The country code exists only in the form mutations; options reference it by formItemEntityKey.
    QHash<QString, QString> codes;
    QString selected;
    for (const QJsonValue &mutation : arr(json, "frameworkUpdates.entityBatchUpdate.mutations")) {
        const QJsonValue choice = at(mutation, "payload.musicFormBooleanChoice");
        const QString id = str(choice, "id");
        const QString code = str(choice, "opaqueToken");
        if (id.isEmpty() || code.isEmpty())
            continue;
        if (!codes.contains(id))
            codes.insert(id, code);
        if (selected.isEmpty() && at(choice, "selected").toBool())
            selected = code;
    }
    QVariantList countries;
    const QJsonValue options = firstIn(arr(sectionList(json), "contents"),
        "musicShelfRenderer.subheaders.0.musicSideAlignedItemRenderer.startItems.0.musicSortFilterButtonRenderer.menu.musicMultiSelectMenuRenderer.options");
    for (const QJsonValue &option : options.toArray()) {
        const QJsonValue r = at(option, "musicMultiSelectMenuItemRenderer");
        const QString code = codes.value(str(r, "formItemEntityKey"));
        const QString name = text(at(r, "title"));
        if (!code.isEmpty() && !name.isEmpty())
            countries.append(QVariantMap{{QStringLiteral("code"), code}, {QStringLiteral("name"), name}});
    }
    result.data[QStringLiteral("countries")] = countries;
    result.data[QStringLiteral("country")] = selected;
    return result;
}

Result accountMenu(const QJsonValue &json)
{
    const QJsonValue header = at(json, "actions.0.openPopupAction.popup.multiPageMenuRenderer.header.activeAccountHeaderRenderer");
    const QString name = text(at(header, "accountName"));
    if (name.isEmpty())
        return Result::fail("badResponse");
    return {{{QStringLiteral("name"), name}, {QStringLiteral("handle"), text(at(header, "channelHandle"))},
             {QStringLiteral("avatar"), thumbnailUrl(at(header, "accountPhoto"))}},
            {}};
}

// The personal profile and the brand accounts. Items of other Google accounts (authuser != 0) and ambiguous ones are dropped.
Result accountSwitcher(const QJsonValue &json)
{
    static const QRegularExpression digits(QStringLiteral("^[0-9]+$"));
    QList<QJsonValue> items;
    collect(json, QStringLiteral("accountItem"), items, true);
    QVariantList personal, brands;
    QSet<QString> seen;
    for (const QJsonValue &entry : std::as_const(items)) {
        const QString name = text(at(entry, "accountName"));
        QList<QJsonValue> urls, tokens;
        collect(entry, QStringLiteral("signinUrl"), urls, true);
        collect(entry, QStringLiteral("pageIdToken"), tokens, true);
        QSet<QString> users, pages;
        for (const QJsonValue &raw : std::as_const(urls)) {
            const QUrlQuery query{QUrl(raw.toString())};
            users.insert(query.queryItemValue(QStringLiteral("authuser")));
            pages.insert(query.queryItemValue(QStringLiteral("pageid")));
        }
        if (name.isEmpty() || users != QSet<QString>{QStringLiteral("0")} || pages.size() != 1)
            continue;
        const QString pageId = *pages.begin();
        if (pageId.isEmpty() ? !tokens.isEmpty() : !digits.match(pageId).hasMatch())
            continue;
        if (seen.contains(pageId))
            continue;
        seen.insert(pageId);
        (pageId.isEmpty() ? personal : brands)
            .append(QVariantMap{{QStringLiteral("name"), name}, {QStringLiteral("pageId"), pageId}, {QStringLiteral("avatar"), thumbnailUrl(at(entry, "accountPhoto"))}});
    }
    return {{{QStringLiteral("items"), personal + brands}}, {}};
}

// Order matters and each pattern replaces its first match only, as in the original app.
QString cleanupTitle(QString name)
{
    static const QList<QRegularExpression> patterns = [] {
        QList<QRegularExpression> list;
        for (const char *raw : {R"(\s*(- topic)$)", R"(\s*vevo$)", R"(\s*[(|\[]official(.*?)[)|\]])",
                                R"(\s*[(|\[]((lyrics?|visualizer|audio)\s*(video)?)[)|\]])", R"(\s*[(|\[](performance video)[)|\]])",
                                R"(\s*[(|\[](clip official)[)|\]])", R"(\s*[(|\[](video version)[)|\]])",
                                R"(\s*[(|\[](HD|HQ)\s*?(?:audio)?[)|\]]$)", R"(\s*[(|\[](live)[)|\]]$)", R"(\s*[(|\[]4K\s*?(?:upgrade)?[)|\]]$)"})
            list.append(QRegularExpression(QString::fromLatin1(raw), QRegularExpression::CaseInsensitiveOption));
        return list;
    }();
    for (const QRegularExpression &pattern : patterns) {
        const QRegularExpressionMatch match = pattern.match(name);
        if (match.hasMatch())
            name.remove(match.capturedStart(), match.capturedLength());
    }
    return name;
}

} // namespace Parser
