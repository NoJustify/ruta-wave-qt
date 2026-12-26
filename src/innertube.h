#pragma once
#include "parser.h"

#include <QJsonObject>
#include <QNetworkAccessManager>
#include <functional>

class Session;

// Client for the music.youtube.com InnerTube API: signed with the session's cookies, or as a guest.
class InnerTube : public QObject {
    Q_OBJECT
public:
    // Error codes: offline, notAvailable, badResponse, rateLimited, signInRequired, sessionEnded, server
    using Done = std::function<void(const QVariantMap &data, const QString &error)>;

    InnerTube(Session *session, QObject *parent = nullptr);

    // Reads. See `operations()` in the .cpp for the list and its arguments.
    void read(const QString &operation, const QVariantMap &args, QObject *context, Done done);
    // Writes: signed-in only and never retried, since a resend can duplicate a playlist.
    void write(const QString &endpoint, const QJsonObject &body, QObject *context, Done done);

    void setLanguage(const QString &language) { m_language = language; }
    QNetworkAccessManager *network() { return &m_network; }

private:
    using Parse = std::function<Parser::Result(const QJsonValue &)>;
    struct Call {
        QString endpoint; // relative to /youtubei/v1, or an absolute path for a GET
        QJsonObject body;
        Parse parse;
        bool mobile = false;
        bool isWrite = false;
    };
    void send(const Call &call, int attempt, QPointer<QObject> context, Done done);
    QNetworkRequest request(const Call &call) const;
    void refreshClientVersion();

    Session *m_session;
    QNetworkAccessManager m_network;
    QString m_clientVersion;
    QString m_language;
    QByteArray m_visitor;
    int m_visitorGeneration = 0;
    int m_refusals = 0; // 401 answers in a row
};
