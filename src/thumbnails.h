#pragma once
#include <QHash>
#include <QImage>
#include <QMutex>
#include <QObject>
#include <QQuickImageProvider>
#include <QUrl>

// Window snapshots for minimized tiles, taken through KWin's ScreenShot2.
class Thumbnails : public QObject
{
    Q_OBJECT
public:
    explicit Thumbnails(QObject *parent = nullptr) : QObject(parent) {}
    void capture(const QString &uuid);
    void forget(const QString &uuid);
    QString source(const QString &uuid) const; // empty until captured
    QImage image(const QString &uuid) const;
Q_SIGNALS:
    void ready(const QString &uuid);
private:
    mutable QMutex m_lock;
    QHash<QString, QImage> m_images;
    QHash<QString, int> m_rev;
};

class ThumbnailProvider : public QQuickImageProvider
{
public:
    explicit ThumbnailProvider(Thumbnails *t) : QQuickImageProvider(QQuickImageProvider::Image), m_t(t) {}
    QImage requestImage(const QString &id, QSize *size, const QSize &) override
    {
        const QImage img = m_t->image(QUrl::fromPercentEncoding(id.section(QLatin1Char('/'), 0, 0).toUtf8()));
        if (size) *size = img.size();
        return img;
    }
private:
    Thumbnails *m_t;
};
