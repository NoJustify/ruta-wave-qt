#include "innertube.h"
#include "session.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QJsonArray>
#include <QJsonDocument>
#include <QLocale>
#include <QNetworkReply>
#include <QPointer>
#include <QRegularExpression>
#include <QSettings>
#include <QTimer>
#include <QWebEngineProfile>

namespace {
const QByteArray kOrigin = "https://music.youtube.com";
constexpr int kMaxAttempts = 3;
constexpr auto kMobileVersion = "7.27.52";
constexpr auto kBuiltInVersion = "1.20261115.14.00";

struct Operation {
    const char *endpoint;
    std::function<QJsonObject(const QVariantMap &)> body;
    Parser::Result (*parse)(const QJsonValue &);
    bool mobile = false;
};

QString arg(const QVariantMap &args, const char *name) { return args.value(QLatin1String(name)).toString(); }

QJsonObject target(const QString &browseId, const QString &params = {})
{
    QJsonObject body{{QStringLiteral("browseId"), browseId}};
    if (!params.isEmpty())
        body[QStringLiteral("params")] = params;
    return body;
}

QJsonObject byTarget(const QVariantMap &args) { return target(arg(args, "browseId"), arg(args, "params")); }
QJsonObject byToken(const QVariantMap &args) { return {{QStringLiteral("continuation"), arg(args, "token")}}; }

std::function<QJsonObject(const QVariantMap &)> fixed(const char *browseId)
{
    return [id = QString::fromLatin1(browseId)](const QVariantMap &) { return target(id); };
}

const QHash<QString, Operation> &operations()
{
    static const QHash<QString, Operation> table{
        {QStringLiteral("browse"), {"browse", byTarget, Parser::browse}}, // browseId, params
        {QStringLiteral("browseMore"), {"browse", byToken, Parser::browse}}, // token (all *More)
        {QStringLiteral("album"), {"browse", byTarget, Parser::album}},
        {QStringLiteral("artist"), {"browse", byTarget, Parser::artist}},
        {QStringLiteral("playlist"), {"browse", byTarget, Parser::playlist}},
        {QStringLiteral("playlistMore"), {"browse", byToken, Parser::playlistMore}},
        {QStringLiteral("podcast"), {"browse", byTarget, Parser::podcast}},
        {QStringLiteral("podcastMore"), {"browse", byToken, Parser::podcastMore}},
        {QStringLiteral("library"), {"browse", byTarget, Parser::library}},
        {QStringLiteral("librarySorted"), {"browse", byToken, Parser::library}},
        {QStringLiteral("libraryMore"), {"browse", byToken, Parser::libraryMore}},
        {QStringLiteral("guide"), {"guide", [](const QVariantMap &) { return QJsonObject(); }, Parser::guide}},
        {QStringLiteral("later"), {"browse", fixed("VLSE"), Parser::later}},
        {QStringLiteral("laterMore"), {"browse", byToken, Parser::laterMore}},
        {QStringLiteral("channels"), {"browse", fixed("FEmusic_library_non_music_audio_channels_list"), Parser::channels}},
        {QStringLiteral("channelsMore"), {"browse", byToken, Parser::channelsMore}},
        {QStringLiteral("history"), {"browse", fixed("FEmusic_history"), Parser::history}},
        {QStringLiteral("charts"), {"browse", [](const QVariantMap &args) { // country
             QJsonObject body = target(QStringLiteral("FEmusic_charts"));
             if (const QString country = arg(args, "country"); !country.isEmpty())
                 body[QStringLiteral("formData")] = QJsonObject{{QStringLiteral("selectedValues"), QJsonArray{country}}};
             return body;
         }, Parser::charts}},
        {QStringLiteral("search"), {"search", [](const QVariantMap &args) { // query, params
             QJsonObject body{{QStringLiteral("query"), arg(args, "query")}};
             if (const QString params = arg(args, "params"); !params.isEmpty())
                 body[QStringLiteral("params")] = params;
             return body;
         }, Parser::search}},
        {QStringLiteral("searchMore"), {"search", byToken, Parser::search}},
        {QStringLiteral("suggest"), {"music/get_search_suggestions", [](const QVariantMap &args) { // query
             return QJsonObject{{QStringLiteral("input"), arg(args, "query")}};
         }, Parser::suggestions}},
        {QStringLiteral("next"), {"next", [](const QVariantMap &args) { // videoId, playlistId, params
             QJsonObject body;
             for (const char *key : {"videoId", "playlistId", "params"}) {
                 if (const QString value = arg(args, key); !value.isEmpty())
                     body[QLatin1String(key)] = value;
             }
             return body;
         }, Parser::watchNext}},
        {QStringLiteral("lyrics"), {"browse", byTarget, Parser::lyrics}},
        {QStringLiteral("timedLyrics"), {"browse", byTarget, Parser::timedLyrics, true}},
        {QStringLiteral("account"), {"account/account_menu", [](const QVariantMap &) { return QJsonObject(); }, Parser::accountMenu}},
        {QStringLiteral("channelsOfAccount"), {"/getAccountSwitcherEndpoint", [](const QVariantMap &) { return QJsonObject(); }, Parser::accountSwitcher}},
    };
    return table;
}

} // namespace

InnerTube::InnerTube(Session *session, QObject *parent)
    : QObject(parent)
    , m_session(session)
    , m_clientVersion(QSettings().value(QStringLiteral("innertube/version"), QString::fromLatin1(kBuiltInVersion)).toString())
{
    m_network.setRedirectPolicy(QNetworkRequest::ManualRedirectPolicy);
    m_network.setTransferTimeout(20000);
    // The visitor id carries the previous identity.
    connect(session, &Session::identityChanged, this, [this] {
        m_visitor.clear();
        ++m_visitorGeneration;
    });
    refreshClientVersion();
}

void InnerTube::refreshClientVersion()
{
    QNetworkRequest page(QUrl(QString::fromLatin1(kOrigin + "/")));
    page.setHeader(QNetworkRequest::UserAgentHeader, m_session->profile()->httpUserAgent());
    page.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    page.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    QNetworkReply *reply = m_network.get(page);
    connect(reply, &QNetworkReply::finished, this, [this, reply] {
        reply->deleteLater();
        static const QRegularExpression pattern(QStringLiteral("\"INNERTUBE_CLIENT_VERSION\":\"([0-9]+\\.[0-9]{8}\\.[0-9]{2}\\.[0-9]{2})\""));
        const QRegularExpressionMatch match = pattern.match(QString::fromUtf8(reply->readAll()));
        if (match.hasMatch()) {
            m_clientVersion = match.captured(1);
            QSettings().setValue(QStringLiteral("innertube/version"), m_clientVersion);
        }
    });
}

QNetworkRequest InnerTube::request(const Call &call) const
{
    const QString origin = QString::fromLatin1(kOrigin);
    const bool isGet = call.endpoint.startsWith(QLatin1Char('/'));
    QNetworkRequest request(QUrl(isGet ? origin + call.endpoint
                                       : origin + QStringLiteral("/youtubei/v1/") + call.endpoint + QStringLiteral("?prettyPrint=false")));
    request.setAttribute(QNetworkRequest::CookieLoadControlAttribute, QNetworkRequest::Manual);
    request.setAttribute(QNetworkRequest::CookieSaveControlAttribute, QNetworkRequest::Manual);
    if (!isGet)
        request.setHeader(QNetworkRequest::ContentTypeHeader, QStringLiteral("application/json"));
    if (call.mobile) {
        // The server gives timed lyrics only to the mobile client; always a guest request.
        request.setHeader(QNetworkRequest::UserAgentHeader,
                          QStringLiteral("com.google.android.apps.youtube.music/%1 (Linux; U; Android 14) gzip").arg(QLatin1String(kMobileVersion)));
        return request;
    }
    request.setHeader(QNetworkRequest::UserAgentHeader, m_session->profile()->httpUserAgent());
    request.setRawHeader("Origin", kOrigin);
    request.setRawHeader("X-Origin", kOrigin);
    if (m_session->isSignedIn()) {
        const QByteArray now = QByteArray::number(QDateTime::currentSecsSinceEpoch());
        const QByteArray hash = QCryptographicHash::hash(now + ' ' + m_session->sapisid() + ' ' + kOrigin, QCryptographicHash::Sha1).toHex();
        request.setRawHeader("Authorization", "SAPISIDHASH " + now + '_' + hash);
        request.setRawHeader("Cookie", m_session->cookieHeader());
        request.setRawHeader("X-Goog-AuthUser", "0");
        if (!m_session->pageId().isEmpty())
            request.setRawHeader("X-Goog-PageId", m_session->pageId().toLatin1());
    } else if (!m_visitor.isEmpty()) {
        request.setRawHeader("X-Goog-Visitor-Id", m_visitor);
    }
    return request;
}

void InnerTube::read(const QString &operation, const QVariantMap &args, QObject *context, Done done)
{
    const auto found = operations().constFind(operation);
    if (found == operations().constEnd()) {
        qWarning("Unknown InnerTube operation %s", qPrintable(operation));
        done({}, QStringLiteral("badResponse"));
        return;
    }
    send({QString::fromLatin1(found->endpoint), found->body(args), found->parse, found->mobile, false}, 1, context, std::move(done));
}

void InnerTube::write(const QString &endpoint, const QJsonObject &body, QObject *context, Done done)
{
    if (!m_session->isSignedIn()) {
        done({}, QStringLiteral("signInRequired"));
        return;
    }
    const Parse keep = [](const QJsonValue &json) { return Parser::Result{json.toObject().toVariantMap(), {}}; };
    send({endpoint, body, keep, false, true}, 1, context, std::move(done));
}

void InnerTube::send(const Call &call, int attempt, QPointer<QObject> context, Done done)
{
    const bool wasSignedIn = m_session->isSignedIn() && !call.mobile;
    const int generation = m_visitorGeneration;
    QNetworkReply *reply;
    if (call.endpoint.startsWith(QLatin1Char('/'))) {
        reply = m_network.get(request(call));
    } else {
        QJsonObject body = call.body;
        const QLocale locale = QLocale::system();
        const QString region = QLocale::territoryToCode(locale.territory());
        body[QStringLiteral("context")] = QJsonObject{{QStringLiteral("client"), QJsonObject{
            {QStringLiteral("clientName"), call.mobile ? QStringLiteral("ANDROID_MUSIC") : QStringLiteral("WEB_REMIX")},
            {QStringLiteral("clientVersion"), call.mobile ? QString::fromLatin1(kMobileVersion) : m_clientVersion},
            {QStringLiteral("hl"), m_language.isEmpty() ? QStringLiteral("en") : m_language},
            {QStringLiteral("gl"), region.size() == 2 ? region : QStringLiteral("US")},
        }}};
        reply = m_network.post(request(call), QJsonDocument(body).toJson(QJsonDocument::Compact));
    }
    connect(reply, &QNetworkReply::finished, this, [=, this] {
        reply->deleteLater();
        const int status = reply->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if ((status == 0 || status >= 500) && !call.isWrite && attempt < kMaxAttempts) {
            QTimer::singleShot(500 * attempt, this, [=, this] {
                if (context)
                    send(call, attempt + 1, context, done);
            });
            return;
        }
        // One refusal may be a hiccup or a wrong clock; the second in a row ends the session.
        bool ended = false;
        if (wasSignedIn && generation == m_visitorGeneration) {
            if (status == 401)
                ended = ++m_refusals >= 2;
            else if (status >= 200 && status < 300)
                m_refusals = 0;
            if (ended) {
                m_refusals = 0;
                m_session->expire();
            }
        }
        if (!context)
            return;
        if (status < 200 || status >= 300) {
            done({}, status == 0 ? QStringLiteral("offline") : ended ? QStringLiteral("sessionEnded")
                         : status == 429 ? QStringLiteral("rateLimited") : QStringLiteral("server"));
            return;
        }
        QByteArray data = reply->readAll();
        if (data.startsWith(")]}'"))
            data.remove(0, 4);
        const QJsonDocument document = QJsonDocument::fromJson(data);
        if (document.isNull()) {
            done({}, QStringLiteral("badResponse"));
            return;
        }
        const QJsonValue json = document.isArray() ? QJsonValue(document.array()) : QJsonValue(document.object());
        if (!wasSignedIn && !call.mobile && generation == m_visitorGeneration) {
            static const QRegularExpression valid(QStringLiteral("^[A-Za-z0-9_%=-]{1,512}$"));
            const QString visitor = Parser::at(json, "responseContext.visitorData").toString();
            if (valid.match(visitor).hasMatch())
                m_visitor = visitor.toLatin1();
        }
        const Parser::Result result = call.parse(json);
        done(result.data, result.error);
    });
}
