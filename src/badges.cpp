#include "badges.h"
#include <QDBusArgument>
#include <QDBusConnection>
#include <QDBusConnectionInterface>

Badges::Badges(QObject *parent)
    : QObject(parent)
{
    auto bus = QDBusConnection::sessionBus();
    bus.connect(QString(), QString(), QStringLiteral("com.canonical.Unity.LauncherEntry"), QStringLiteral("Update"),
                this, SLOT(update(QDBusMessage)));
    // Many apps only publish badges while this name is owned. Queue, so Plasma keeps it if it has it.
    bus.interface()->registerService(QStringLiteral("com.canonical.Unity"), QDBusConnectionInterface::QueueService,
                                     QDBusConnectionInterface::AllowReplacement);
    connect(bus.interface(), &QDBusConnectionInterface::serviceOwnerChanged, this, &Badges::ownerChanged);
}

void Badges::update(const QDBusMessage &msg)
{
    const auto args = msg.arguments();
    if (args.size() < 2) return;
    QString id = args.at(0).toString();
    if (!id.startsWith(QLatin1String("application://"))) return;
    id = id.mid(14);
    const auto props = qdbus_cast<QVariantMap>(args.at(1));
    Badge &b = m_badges[id];
    m_owner[id] = msg.service();
    if (props.contains(QStringLiteral("count"))) b.count = props.value(QStringLiteral("count")).toLongLong();
    if (props.contains(QStringLiteral("count-visible"))) b.countVisible = props.value(QStringLiteral("count-visible")).toBool();
    if (props.contains(QStringLiteral("progress"))) b.progress = qBound(0.0, props.value(QStringLiteral("progress")).toDouble(), 1.0);
    if (props.contains(QStringLiteral("progress-visible"))) b.progressVisible = props.value(QStringLiteral("progress-visible")).toBool();
    if (props.contains(QStringLiteral("urgent"))) b.urgent = props.value(QStringLiteral("urgent")).toBool();
    Q_EMIT changed();
}

void Badges::ownerChanged(const QString &name, const QString &, const QString &newOwner)
{
    if (!newOwner.isEmpty()) return;
    bool any = false;
    for (auto it = m_owner.begin(); it != m_owner.end();) {
        if (it.value() == name) {
            m_badges.remove(it.key());
            it = m_owner.erase(it);
            any = true;
        } else {
            ++it;
        }
    }
    if (any) Q_EMIT changed();
}
