#pragma once
#include <QAbstractListModel>
#include <QFileInfo>
#include <QFileSystemWatcher>

// Contents of a folder stack, newest first by default.
class FolderModel : public QAbstractListModel
{
    Q_OBJECT
    Q_PROPERTY(QString path READ path WRITE setPath NOTIFY changed)
    Q_PROPERTY(QString sortBy READ sortBy WRITE setSortBy NOTIFY changed)
    Q_PROPERTY(int count READ count NOTIFY changed)
public:
    enum Role { NameRole = Qt::UserRole + 1, PathRole, IconRole, ImageRole };
    explicit FolderModel(QObject *parent = nullptr);
    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : m_files.size(); }
    int count() const { return m_files.size(); }
    QVariant data(const QModelIndex &i, int role) const override;
    QHash<int, QByteArray> roleNames() const override;
    QString path() const { return m_path; }
    void setPath(const QString &p);
    QString sortBy() const { return m_sort; }
    void setSortBy(const QString &s);
Q_SIGNALS:
    void changed();
private:
    void reload();
    QString m_path, m_sort = QStringLiteral("date");
    QFileInfoList m_files;
    QFileSystemWatcher m_watch;
};
