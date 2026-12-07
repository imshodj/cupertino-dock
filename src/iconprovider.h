#pragma once
#include <QIcon>
#include <QQuickImageProvider>
#include <QUrl>

// image://icon/<percent-encoded theme name or absolute path>
class IconProvider : public QQuickImageProvider
{
public:
    IconProvider() : QQuickImageProvider(QQuickImageProvider::Pixmap) {}
    QPixmap requestPixmap(const QString &id, QSize *size, const QSize &requested) override
    {
        const QString name = QUrl::fromPercentEncoding(id.toUtf8());
        const QSize want = requested.width() > 0 ? requested : QSize(256, 256);
        QIcon icon = name.startsWith(QLatin1Char('/')) ? QIcon(name) : QIcon::fromTheme(name);
        QPixmap pm = icon.pixmap(want, 1.0);
        if (pm.isNull()) pm = QIcon::fromTheme(QStringLiteral("application-x-executable")).pixmap(want, 1.0);
        // Themes without a large variant hand back a small bitmap.
        if (!pm.isNull() && qMax(pm.width(), pm.height()) < want.width() / 2)
            pm = pm.scaled(want, Qt::KeepAspectRatio, Qt::SmoothTransformation);
        if (size) *size = pm.size();
        return pm;
    }
};
