#include "thumbnails.h"
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCallWatcher>
#include <QDBusPendingReply>
#include <QDBusUnixFileDescriptor>
#include <QFile>
#include <QFutureWatcher>
#include <QtConcurrentRun>
#include <fcntl.h>
#include <poll.h>
#include <unistd.h>

static QByteArray drain(int fd, qsizetype expected)
{
    QByteArray data;
    data.reserve(expected);
    char buf[1 << 16];
    while (data.size() < expected) {
        pollfd p{fd, POLLIN, 0};
        if (poll(&p, 1, 2000) <= 0) break;
        const ssize_t n = read(fd, buf, sizeof buf);
        if (n <= 0) break;
        data.append(buf, n);
    }
    close(fd);
    return data;
}

void Thumbnails::capture(const QString &uuid)
{
    int fds[2];
    if (pipe2(fds, O_CLOEXEC) != 0) return;
    auto msg = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"), QStringLiteral("/org/kde/KWin/ScreenShot2"),
                                              QStringLiteral("org.kde.KWin.ScreenShot2"), QStringLiteral("CaptureWindow"));
    msg << uuid << QVariantMap{{QStringLiteral("include-decoration"), true}, {QStringLiteral("include-shadow"), false}}
        << QVariant::fromValue(QDBusUnixFileDescriptor(fds[1]));
    close(fds[1]); // QDBusUnixFileDescriptor holds its own duplicate
    const int readFd = fds[0];

    auto *w = new QDBusPendingCallWatcher(QDBusConnection::sessionBus().asyncCall(msg, 4000), this);
    connect(w, &QDBusPendingCallWatcher::finished, this, [this, uuid, readFd](QDBusPendingCallWatcher *w) {
        w->deleteLater();
        const QDBusPendingReply<QVariantMap> reply = *w;
        if (reply.isError()) {
            qWarning("thumbnail: %s", qPrintable(reply.error().message()));
            close(readFd);
            return;
        }
        const QVariantMap r = reply.value();
        const int width = r.value(QStringLiteral("width")).toInt();
        const int height = r.value(QStringLiteral("height")).toInt();
        const int stride = r.value(QStringLiteral("stride")).toInt();
        const auto format = QImage::Format(r.value(QStringLiteral("format")).toInt());
        if (width <= 0 || height <= 0 || stride < width || format <= QImage::Format_Invalid || format >= QImage::NImageFormats) {
            close(readFd);
            return;
        }
        auto *fw = new QFutureWatcher<QImage>(this);
        connect(fw, &QFutureWatcher<QImage>::finished, this, [this, fw, uuid] {
            fw->deleteLater();
            const QImage img = fw->result();
            if (img.isNull()) return;
            {
                QMutexLocker l(&m_lock);
                m_images.insert(uuid, img);
                ++m_rev[uuid];
            }
            Q_EMIT ready(uuid);
        });
        fw->setFuture(QtConcurrent::run([=]() -> QImage {
            const QByteArray data = drain(readFd, qsizetype(stride) * height);
            if (data.size() < qsizetype(stride) * height) return {};
            const QImage full(reinterpret_cast<const uchar *>(data.constData()), width, height, stride, format);
            return full.scaled(320, 320, Qt::KeepAspectRatio, Qt::SmoothTransformation)
                .convertToFormat(QImage::Format_ARGB32_Premultiplied);
        }));
    });
}

void Thumbnails::forget(const QString &uuid)
{
    QMutexLocker l(&m_lock);
    m_images.remove(uuid);
    m_rev.remove(uuid);
}

QString Thumbnails::source(const QString &uuid) const
{
    QMutexLocker l(&m_lock);
    return m_images.contains(uuid) ? QStringLiteral("image://window/%1/%2").arg(uuid).arg(m_rev.value(uuid)) : QString();
}

QImage Thumbnails::image(const QString &uuid) const
{
    QMutexLocker l(&m_lock);
    return m_images.value(uuid);
}
