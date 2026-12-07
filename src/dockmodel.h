#pragma once
#include <KService>
#include <QAbstractListModel>
#include <QElapsedTimer>
#include <QHash>
#include <QPersistentModelIndex>
#include <QRect>
#include <QTimer>
#include <QUrl>

class Badges;
class Config;
class Thumbnails;
class QQuickItem;
namespace TaskManager { class TasksModel; }

struct WindowInfo {
    QPersistentModelIndex index;
    QString uuid, title, appKey;
    bool minimized = false, active = false, attention = false;
    qint64 lastActivated = 0, pid = 0;
    QRect geometry;
};

struct DockEntry {
    QString key;  // stable identity: app:<id>, win:<uuid>, dir:<path>, sep:<n>, launchpad, trash
    QString kind; // app | launchpad | separator | folder | window | trash
    QString name, icon, thumb;
    bool running = false, launching = false, attention = false, pinned = false;
    bool leaving = false; // gone from the source, still shrinking on screen
    QString badge;
    double progress = -1;
    bool operator==(const DockEntry &) const = default;
};

// One row per Dock tile. Rows keep their identity while an app goes
// launcher -> starting -> running, so delegates (and animations) survive.
class DockModel : public QAbstractListModel
{
    Q_OBJECT
public:
    enum Role { KeyRole = Qt::UserRole + 1, KindRole, NameRole, IconRole, ThumbRole, RunningRole, LaunchingRole,
                AttentionRole, PinnedRole, LeavingRole, BadgeRole, ProgressRole };
    DockModel(Config *config, Badges *badges, Thumbnails *thumbs, QObject *parent = nullptr);

    int rowCount(const QModelIndex &p = {}) const override { return p.isValid() ? 0 : m_items.size(); }
    QVariant data(const QModelIndex &i, int role) const override;
    QHash<int, QByteArray> roleNames() const override;

    Q_INVOKABLE void activate(const QString &key);
    Q_INVOKABLE void newInstance(const QString &key);
    Q_INVOKABLE void finishLeaving(const QString &key);
    Q_INVOKABLE void dragMove(int from, int to); // live reorder while dragging
    Q_INVOKABLE void commitOrder(const QString &dragged); // persist order after a drop
    Q_INVOKABLE void unpin(const QString &key);
    Q_INVOKABLE QVariantList menu(const QString &key, bool alt) const;
    Q_INVOKABLE void menuAction(const QString &key, const QString &id);
    Q_INVOKABLE bool dropUrls(const QString &key, const QList<QUrl> &urls);
    Q_INVOKABLE void addUrls(const QList<QUrl> &urls, int beforeRow);
    Q_INVOKABLE QStringList visibleWindows() const;
    Q_INVOKABLE void publishWindow(const QString &uuid, const QRect &rect, QQuickItem *item);
    Q_INVOKABLE QString appKeyOf(const QString &uuid) const;
    Q_INVOKABLE bool overlapsWindow(const QRect &globalRect) const;
    void setTrashFull(bool full);

Q_SIGNALS:
    void aboutToReorder();
    void reordered();
    void windowsChanged();
    void openFolderRequested(const QString &key);
    void emptyTrashRequested();
    void settingsRequested();

private:
    void scheduleRebuild() { if (!m_rebuild.isActive()) m_rebuild.start(); }
    void rebuild();
    void apply(const QList<DockEntry> &wanted);
    DockEntry appEntry(const QString &key) const;
    QList<WindowInfo> windowsOf(const QString &key) const;
    KService::Ptr service(const QString &appKey) const;
    void launch(const QString &key, const QList<QUrl> &urls = {}, const QString &action = {});
    const DockEntry *find(const QString &key) const;
    static QString autostartPath(const QString &storageId);

    Config *m_config;
    Badges *m_badges;
    Thumbnails *m_thumbs;
    TaskManager::TasksModel *m_tasks;
    QList<DockEntry> m_items;
    QList<WindowInfo> m_windows;
    QStringList m_runOrder; // unpinned running apps, in launch order
    QHash<QString, qint64> m_launching;
    QHash<QString, QString> m_fallbackIcon;
    QSet<QString> m_startups, m_minimizedBefore;
    QTimer m_rebuild, m_launchTimeout;
    QElapsedTimer m_clock;
    bool m_trashFull = false;
    bool m_dragging = false;
};
