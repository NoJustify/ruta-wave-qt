#pragma once
#include <QObject>
#include <QVariantMap>
#include <QtQml/qqmlregistration.h>

class InnerTube;

// A catalogue read owned by a QML page: `run()` starts it, a newer `run()` replaces it, and it dies with the page.
class ApiRequest : public QObject {
    Q_OBJECT
    QML_ELEMENT
    Q_PROPERTY(bool loading READ isLoading NOTIFY changed)
    Q_PROPERTY(QString error READ error NOTIFY changed)
public:
    using QObject::QObject;
    static void setApi(InnerTube *api) { s_api = api; }
    bool isLoading() const { return m_loading; }
    QString error() const { return m_error; }

    Q_INVOKABLE void run(const QString &operation, const QVariantMap &args = {});
    Q_INVOKABLE void cancel();

signals:
    void changed();
    void done(const QVariantMap &data);
    void failed(const QString &error);

private:
    static InnerTube *s_api;
    int m_id = 0;
    bool m_loading = false;
    QString m_error;
};
