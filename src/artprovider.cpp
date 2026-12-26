#include "artprovider.h"

#include <QCoreApplication>
#include <QImageReader>
#include <QNetworkAccessManager>
#include <QNetworkDiskCache>
#include <QNetworkReply>
#include <QPainter>
#include <QPainterPath>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QThreadPool>

QNetworkAccessManager *ArtProvider::network()
{
    static QNetworkAccessManager *manager = [] {
        auto *created = new QNetworkAccessManager(qApp);
        auto *cache = new QNetworkDiskCache(created);
        cache->setCacheDirectory(QStandardPaths::writableLocation(QStandardPaths::CacheLocation) + QStringLiteral("/artwork"));
        cache->setMaximumCacheSize(200 * 1024 * 1024);
        created->setCache(cache);
        created->setTransferTimeout(20000);
        return created;
    }();
    return manager;
}

QString ArtProvider::sized(const QString &url, int side)
{
    static const QRegularExpression box(QStringLiteral("=w\\d+-h\\d+")), square(QStringLiteral("=s\\d+"));
    QString out = url;
    out.replace(box, QStringLiteral("=w%1-h%1").arg(side));
    out.replace(square, QStringLiteral("=s%1").arg(side));
    return out;
}

namespace {

class ArtResponse : public QQuickImageResponse {
public:
    ArtResponse(QString url, int radius, QSize size)
        : m_url(std::move(url))
        , m_radius(radius)
        , m_size(size)
    {
        // Created on the QML loader thread; the network manager lives on the main one.
        moveToThread(qApp->thread());
        QMetaObject::invokeMethod(this, [this] { start(); }, Qt::QueuedConnection);
    }
    QQuickTextureFactory *textureFactory() const override { return QQuickTextureFactory::textureFactoryForImage(m_image); }
    QString errorString() const override { return m_error; }
    // The cover scrolled away before it arrived.
    void cancel() override
    {
        QMetaObject::invokeMethod(this, [this] {
            if (m_reply)
                m_reply->abort();
        }, Qt::QueuedConnection);
    }

private:
    void start()
    {
        const QUrl url(m_url);
        if (url.scheme() != QLatin1String("https")) {
            m_error = QStringLiteral("no image");
            emit finished();
            return;
        }
        QNetworkRequest request{url};
        request.setAttribute(QNetworkRequest::CacheLoadControlAttribute, QNetworkRequest::PreferCache);
        m_reply = ArtProvider::network()->get(request);
        connect(m_reply, &QNetworkReply::finished, this, [this] {
            m_reply->deleteLater();
            const QByteArray data = m_reply->error() == QNetworkReply::NoError ? m_reply->readAll() : QByteArray();
            m_reply = nullptr;
            // Decoding and scaling a page of covers would stall the interface. The engine keeps this object until finished().
            QThreadPool::globalInstance()->start([this, data] {
                const QImage source = QImage::fromData(data);
                QImage image = source.isNull() ? QImage() : shape(source);
                // Back on this object's thread: the engine may delete it as soon as finished() is out.
                QMetaObject::invokeMethod(this, [this, image = std::move(image)] {
                    if (image.isNull())
                        m_error = QStringLiteral("no image");
                    else
                        m_image = image;
                    emit finished();
                }, Qt::QueuedConnection);
            });
        });
    }

    QImage shape(const QImage &source) const
    {
        const QImage scaled = source.scaled(m_size, Qt::KeepAspectRatioByExpanding, Qt::SmoothTransformation);
        QImage out(m_size, QImage::Format_ARGB32_Premultiplied);
        out.fill(Qt::transparent);
        QPainter painter(&out);
        painter.setRenderHint(QPainter::Antialiasing);
        QBrush brush(scaled);
        brush.setTransform(QTransform::fromTranslate((m_size.width() - scaled.width()) / 2.0, (m_size.height() - scaled.height()) / 2.0));
        painter.setPen(Qt::NoPen);
        painter.setBrush(brush);
        const double radius = std::min(m_size.width(), m_size.height()) * m_radius / 100.0;
        painter.drawRoundedRect(QRectF(QPointF(), QSizeF(m_size)), radius, radius);
        return out;
    }

    QNetworkReply *m_reply = nullptr;
    QString m_url;
    int m_radius;
    QSize m_size;
    QImage m_image;
    QString m_error;
};

} // namespace

ArtProvider::ArtProvider() { network(); }

QQuickImageResponse *ArtProvider::requestImageResponse(const QString &id, const QSize &requestedSize)
{
    const qsizetype slash = id.indexOf(QLatin1Char('/'));
    const int radius = id.left(slash).toInt();
    const QSize size = requestedSize.isValid() && !requestedSize.isEmpty() ? requestedSize.boundedTo({2048, 2048}) : QSize(256, 256);
    const QString url = QUrl::fromPercentEncoding(id.mid(slash + 1).toLatin1());
    return new ArtResponse(sized(url, std::max(size.width(), size.height())), radius, size);
}
