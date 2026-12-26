#pragma once
#include <QQuickAsyncImageProvider>

class QNetworkAccessManager;

// image://art/<radius>/<url>: a cover cropped to the requested size with rounded corners baked in, so a list
// of covers needs no per-item mask. `radius` is a share of the shorter side in percent: 0 square, 50 circle.
class ArtProvider : public QQuickAsyncImageProvider {
public:
    ArtProvider();
    QQuickImageResponse *requestImageResponse(const QString &id, const QSize &requestedSize) override;

    // Google's image hosts scale on request: asks for `side` pixels instead of the listed size.
    static QString sized(const QString &url, int side);
    static QNetworkAccessManager *network();
};
