#include "config.h"
#include <KApplicationTrader>
#include <KService>
#include <QDir>
#include <QFile>
#include <QStandardPaths>
#include <QUrl>

static QString configPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/cupertino-dockrc");
}

Config::Config(QObject *parent)
    : QObject(parent)
    , m_s(configPath(), QSettings::IniFormat)
{
    if (!m_s.contains(QStringLiteral("pinned"))) {
        m_s.setValue(QStringLiteral("pinned"), importPlasmaLaunchers());
    }
    if (!m_s.contains(QStringLiteral("folders"))) {
        m_s.setValue(QStringLiteral("folders"), QStringList{QStandardPaths::writableLocation(QStandardPaths::DownloadLocation)});
    }
}

void Config::store(const QString &key, int v, int old)
{
    if (v == old) return;
    m_s.setValue(key, v);
    Q_EMIT changed();
}

void Config::setPinned(const QStringList &l)
{
    if (l == pinned()) return;
    m_s.setValue(QStringLiteral("pinned"), l);
    Q_EMIT itemsChanged();
}

void Config::setFolders(const QStringList &l)
{
    if (l == folders()) return;
    m_s.setValue(QStringLiteral("folders"), l);
    Q_EMIT itemsChanged();
}

static QString folderKey(const QString &path, const QString &name)
{
    return QStringLiteral("folder-%1/%2").arg(QString::fromLatin1(path.toUtf8().toHex()), name);
}

QString Config::folderOption(const QString &path, const QString &name, const QString &fallback) const
{
    return m_s.value(folderKey(path, name), fallback).toString();
}

void Config::setFolderOption(const QString &path, const QString &name, const QString &value)
{
    m_s.setValue(folderKey(path, name), value);
}

// First run: start from whatever is pinned to the Plasma task manager.
QStringList Config::importPlasmaLaunchers() const
{
    QStringList out{QStringLiteral("launchpad")};
    auto add = [&out](const KService::Ptr &s) {
        if (s && !out.contains(s->storageId())) out << s->storageId();
    };
    auto resolve = [&add](const QString &entry) {
        // Entries may carry an "[activity,...]\n" prefix.
        const QString e = entry.section(QLatin1Char('\n'), -1).section(QStringLiteral("\\n"), -1).trimmed();
        if (e == QLatin1String("preferred://filemanager")) {
            add(KApplicationTrader::preferredService(QStringLiteral("inode/directory")));
        } else if (e == QLatin1String("preferred://browser")) {
            add(KApplicationTrader::preferredService(QStringLiteral("x-scheme-handler/https")));
        } else if (e.startsWith(QLatin1String("applications:"))) {
            add(KService::serviceByStorageId(e.mid(13)));
        } else if (e.startsWith(QLatin1String("file://"))) {
            add(KService::serviceByDesktopPath(QUrl(e).toLocalFile()));
        }
    };

    QFile f(QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation)
            + QStringLiteral("/plasma-org.kde.plasma.desktop-appletsrc"));
    if (f.open(QIODevice::ReadOnly)) {
        const auto lines = QString::fromUtf8(f.readAll()).split(QLatin1Char('\n'));
        for (const QString &line : lines) {
            if (!line.startsWith(QLatin1String("launchers="))) continue;
            for (const QString &e : line.mid(10).split(QLatin1Char(','))) resolve(e);
        }
    }
    if (out.size() == 1) {
        resolve(QStringLiteral("preferred://filemanager"));
        resolve(QStringLiteral("preferred://browser"));
        resolve(QStringLiteral("applications:org.kde.konsole.desktop"));
        resolve(QStringLiteral("applications:systemsettings.desktop"));
    }
    // Finder comes first on a Mac, then Launchpad.
    if (out.size() > 1) out.swapItemsAt(0, 1);
    return out;
}
