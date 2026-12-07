#pragma once
#include <QDBusMessage>
#include <QHash>
#include <QObject>

struct Badge {
    qint64 count = 0;
    bool countVisible = false;
    double progress = 0;
    bool progressVisible = false;
    bool urgent = false;
};

// Receives com.canonical.Unity.LauncherEntry updates (unread counts, progress).
class Badges : public QObject
{
    Q_OBJECT
public:
    explicit Badges(QObject *parent = nullptr);
    Badge value(const QString &storageId) const { return m_badges.value(storageId); }
Q_SIGNALS:
    void changed();
private Q_SLOTS:
    void update(const QDBusMessage &msg);
    void ownerChanged(const QString &name, const QString &oldOwner, const QString &newOwner);
private:
    QHash<QString, Badge> m_badges;
    QHash<QString, QString> m_owner; // storageId -> unique bus name
};
