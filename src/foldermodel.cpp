#include "foldermodel.h"
#include <QDir>
#include <QIcon>
#include <QMimeDatabase>
#include <QUrl>
#include <algorithm>

FolderModel::FolderModel(QObject *parent)
    : QAbstractListModel(parent)
{
    connect(&m_watch, &QFileSystemWatcher::directoryChanged, this, &FolderModel::reload);
}

void FolderModel::setPath(const QString &p)
{
    if (p == m_path) return;
    if (!m_path.isEmpty()) m_watch.removePath(m_path);
    m_path = p;
    if (!p.isEmpty()) m_watch.addPath(p);
    reload();
}

void FolderModel::setSortBy(const QString &s)
{
    if (s == m_sort) return;
    m_sort = s;
    reload();
}

void FolderModel::reload()
{
    beginResetModel();
    m_files = m_path.isEmpty() ? QFileInfoList{}
                               : QDir(m_path).entryInfoList(QDir::AllEntries | QDir::NoDotAndDotDot, QDir::Name | QDir::IgnoreCase | QDir::LocaleAware);
    if (m_sort == QLatin1String("date")) {
        // ctime is the closest thing to Finder's "Date Added": it changes when a file is moved in.
        std::stable_sort(m_files.begin(), m_files.end(), [](const QFileInfo &a, const QFileInfo &b) {
            return a.metadataChangeTime() > b.metadataChangeTime();
        });
    } else if (m_sort == QLatin1String("kind")) {
        std::stable_sort(m_files.begin(), m_files.end(), [](const QFileInfo &a, const QFileInfo &b) {
            if (a.isDir() != b.isDir()) return a.isDir();
            return a.suffix().compare(b.suffix(), Qt::CaseInsensitive) < 0;
        });
    }
    endResetModel();
    Q_EMIT changed();
}

QVariant FolderModel::data(const QModelIndex &i, int role) const
{
    if (!i.isValid() || i.row() >= m_files.size()) return {};
    const QFileInfo &f = m_files.at(i.row());
    static QMimeDatabase db;
    switch (role) {
    case NameRole: return f.fileName();
    case PathRole: return f.absoluteFilePath();
    case IconRole: {
        if (f.isDir()) return QStringLiteral("folder");
        const QMimeType m = db.mimeTypeForFile(f, QMimeDatabase::MatchExtension);
        return QIcon::hasThemeIcon(m.iconName()) ? m.iconName() : m.genericIconName();
    }
    case ImageRole: {
        const QString n = db.mimeTypeForFile(f, QMimeDatabase::MatchExtension).name();
        const bool ok = n == QLatin1String("image/png") || n == QLatin1String("image/jpeg") || n == QLatin1String("image/webp")
            || n == QLatin1String("image/gif") || n == QLatin1String("image/bmp");
        return ok && f.size() < 40 * 1024 * 1024 ? QUrl::fromLocalFile(f.absoluteFilePath()).toString(QUrl::FullyEncoded) : QString();
    }
    }
    return {};
}

QHash<int, QByteArray> FolderModel::roleNames() const
{
    return {{NameRole, "fileName"}, {PathRole, "filePath"}, {IconRole, "iconName"}, {ImageRole, "preview"}};
}
