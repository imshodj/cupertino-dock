#include "dockmodel.h"
#include "badges.h"
#include "config.h"
#include "thumbnails.h"

#include <KIO/ApplicationLauncherJob>
#include <KIO/CopyJob>
#include <KIO/DeleteOrTrashJob>
#include <KIO/JobUiDelegateFactory>
#include <KIO/OpenFileManagerWindowJob>
#include <KIO/OpenUrlJob>
#include <KJobUiDelegate>
#include <KServiceAction>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusPendingCall>
#include <QDateTime>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QQuickItem>
#include <QStandardPaths>
#include <abstracttasksmodel.h>
#include <algorithm>
#include <csignal>
#include <tasksmodel.h>

using TaskManager::AbstractTasksModel;
using TaskManager::TasksModel;

static constexpr int LaunchTimeoutMs = 20000;
static constexpr int MaxRecents = 3;
static const QString AppPrefix = QStringLiteral("app:");

static KJobUiDelegate *errorDialogs()
{
    return KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, nullptr);
}

DockModel::DockModel(Config *config, Badges *badges, Thumbnails *thumbs, QObject *parent)
    : QAbstractListModel(parent)
    , m_config(config)
    , m_badges(badges)
    , m_thumbs(thumbs)
    , m_tasks(new TasksModel(this))
{
    m_clock.start();
    m_rebuild.setSingleShot(true);
    m_rebuild.setInterval(0);
    connect(&m_rebuild, &QTimer::timeout, this, &DockModel::rebuild);
    m_launchTimeout.setInterval(1000);
    connect(&m_launchTimeout, &QTimer::timeout, this, &DockModel::scheduleRebuild);

    // Flat list of windows; grouping per app happens in rebuild().
    m_tasks->classBegin();
    m_tasks->setFilterByVirtualDesktop(false);
    m_tasks->setFilterByScreen(false);
    m_tasks->setFilterByActivity(false);
    m_tasks->setGroupMode(TasksModel::GroupDisabled);
    m_tasks->setSortMode(TasksModel::SortDisabled);
    m_tasks->componentComplete();
    connect(m_tasks, &QAbstractItemModel::rowsInserted, this, &DockModel::scheduleRebuild);
    connect(m_tasks, &QAbstractItemModel::rowsRemoved, this, &DockModel::scheduleRebuild);
    connect(m_tasks, &QAbstractItemModel::dataChanged, this, &DockModel::scheduleRebuild);
    connect(m_tasks, &QAbstractItemModel::modelReset, this, &DockModel::scheduleRebuild);

    connect(m_config, &Config::changed, this, &DockModel::scheduleRebuild);
    connect(m_config, &Config::itemsChanged, this, &DockModel::scheduleRebuild);
    connect(m_badges, &Badges::changed, this, &DockModel::scheduleRebuild);
    connect(m_thumbs, &Thumbnails::ready, this, &DockModel::scheduleRebuild);
    rebuild();
}

QHash<int, QByteArray> DockModel::roleNames() const
{
    return {{KeyRole, "key"}, {KindRole, "kind"}, {NameRole, "name"}, {IconRole, "iconName"}, {ThumbRole, "thumb"},
            {RunningRole, "running"}, {LaunchingRole, "launching"}, {AttentionRole, "attention"}, {PinnedRole, "pinned"},
            {LeavingRole, "leaving"}, {BadgeRole, "badge"}, {ProgressRole, "progress"}};
}

QVariant DockModel::data(const QModelIndex &i, int role) const
{
    if (!i.isValid() || i.row() >= m_items.size()) return {};
    const DockEntry &e = m_items.at(i.row());
    switch (role) {
    case KeyRole: return e.key;
    case KindRole: return e.kind;
    case NameRole: return e.name;
    case IconRole: return e.icon;
    case ThumbRole: return e.thumb;
    case RunningRole: return e.running;
    case LaunchingRole: return e.launching;
    case AttentionRole: return e.attention;
    case PinnedRole: return e.pinned;
    case LeavingRole: return e.leaving;
    case BadgeRole: return e.badge;
    case ProgressRole: return e.progress;
    }
    return {};
}

const DockEntry *DockModel::find(const QString &key) const
{
    for (const DockEntry &e : m_items)
        if (e.key == key) return &e;
    return nullptr;
}

KService::Ptr DockModel::service(const QString &appKey) const
{
    if (!appKey.startsWith(AppPrefix)) return {};
    return KService::serviceByStorageId(appKey.mid(AppPrefix.size()));
}

QList<WindowInfo> DockModel::windowsOf(const QString &key) const
{
    QList<WindowInfo> out;
    for (const WindowInfo &w : m_windows)
        if (w.appKey == key) out << w;
    std::sort(out.begin(), out.end(), [](const WindowInfo &a, const WindowInfo &b) { return a.lastActivated > b.lastActivated; });
    return out;
}

DockEntry DockModel::appEntry(const QString &key) const
{
    DockEntry e;
    e.key = key;
    e.kind = QStringLiteral("app");
    const QString id = key.mid(AppPrefix.size());
    const KService::Ptr s = service(key);
    e.name = s ? s->name() : id;
    e.icon = s && !s->icon().isEmpty() ? s->icon() : m_fallbackIcon.value(key, id);
    for (const WindowInfo &w : m_windows) {
        if (w.appKey != key) continue;
        e.running = true;
        e.attention |= w.attention && !w.active;
        if (!s && !w.title.isEmpty()) e.name = w.title;
    }
    e.launching = !e.running && (m_launching.contains(key) || m_startups.contains(key));
    const Badge b = m_badges->value(id);
    if (b.countVisible && b.count > 0) e.badge = b.count > 999 ? QStringLiteral("999+") : QString::number(b.count);
    if (b.progressVisible) e.progress = b.progress;
    e.attention |= b.urgent;
    return e;
}

static DockEntry separator(const QString &key)
{
    DockEntry e;
    e.key = key;
    e.kind = QStringLiteral("separator");
    return e;
}

void DockModel::rebuild()
{
    // Reordering under an active drag would fight the pointer.
    if (m_dragging) return;

    auto keyFor = [](const QModelIndex &i) {
        const QString storage = i.data(AbstractTasksModel::StorageId).toString();
        if (!storage.isEmpty()) return AppPrefix + storage;
        const QUrl url = i.data(AbstractTasksModel::LauncherUrlWithoutIcon).toUrl();
        if (url.scheme() == QLatin1String("applications")) return AppPrefix + url.path();
        if (url.isLocalFile()) {
            if (const auto s = KService::serviceByDesktopPath(url.toLocalFile())) return AppPrefix + s->storageId();
        }
        const QString appId = i.data(AbstractTasksModel::AppId).toString();
        if (const auto s = KService::serviceByDesktopName(appId)) return AppPrefix + s->storageId();
        return AppPrefix + appId;
    };

    m_windows.clear();
    m_startups.clear();
    QSet<QString> running, minimized;
    for (int r = 0; r < m_tasks->rowCount(); ++r) {
        const QModelIndex i = m_tasks->index(r, 0);
        if (i.data(AbstractTasksModel::IsStartup).toBool()) {
            m_startups << keyFor(i);
            continue;
        }
        if (!i.data(AbstractTasksModel::IsWindow).toBool() || i.data(AbstractTasksModel::SkipTaskbar).toBool()) continue;
        WindowInfo w;
        w.index = i;
        const auto ids = i.data(AbstractTasksModel::WinIdList).toList();
        w.uuid = ids.isEmpty() ? QString() : ids.first().toString();
        w.title = i.data(Qt::DisplayRole).toString();
        w.appKey = keyFor(i);
        w.minimized = i.data(AbstractTasksModel::IsMinimized).toBool();
        w.active = i.data(AbstractTasksModel::IsActive).toBool();
        w.attention = i.data(AbstractTasksModel::IsDemandingAttention).toBool();
        const QVariant last = i.data(AbstractTasksModel::LastActivated); // QTime or QDateTime depending on the Plasma version
        w.lastActivated = last.typeId() == QMetaType::QTime ? last.toTime().msecsSinceStartOfDay() : last.toDateTime().toMSecsSinceEpoch();
        w.pid = i.data(AbstractTasksModel::AppPid).toLongLong();
        w.geometry = i.data(AbstractTasksModel::Geometry).toRect();
        if (w.uuid.isEmpty()) continue;
        if (!service(w.appKey) && !m_fallbackIcon.contains(w.appKey)) {
            const QString n = i.data(Qt::DecorationRole).value<QIcon>().name();
            if (!n.isEmpty()) m_fallbackIcon.insert(w.appKey, n);
        }
        running << w.appKey;
        if (w.minimized) {
            minimized << w.uuid;
            if (!m_minimizedBefore.contains(w.uuid)) m_thumbs->capture(w.uuid);
        }
        m_windows << w;
    }
    for (const QString &gone : m_minimizedBefore - minimized) m_thumbs->forget(gone);
    m_minimizedBefore = minimized;

    const qint64 now = m_clock.elapsed();
    m_launching.removeIf([&](auto it) { return running.contains(it.key()) || it.value() < now; });
    m_launching.isEmpty() ? m_launchTimeout.stop() : (m_launchTimeout.isActive() ? void() : m_launchTimeout.start());

    QList<DockEntry> wanted;
    QSet<QString> placed;
    const QStringList pinned = m_config->pinned();
    for (const QString &id : pinned) {
        DockEntry e;
        if (id == QLatin1String("launchpad")) {
            e.key = e.kind = id;
            e.name = tr("Launchpad");
            e.icon = QStringLiteral("view-app-grid");
        } else {
            const QString key = AppPrefix + id;
            if (!KService::serviceByStorageId(id) && !running.contains(key)) continue; // uninstalled
            e = appEntry(key);
        }
        e.pinned = true;
        if (placed.contains(e.key)) continue;
        placed << e.key;
        wanted << e;
    }

    // Unpinned: running ones in launch order, then up to three recently used.
    QStringList recents = m_config->recents();
    const QStringList oldRecents = recents;
    m_runOrder.removeIf([&](const QString &k) { return !running.contains(k) && !m_launching.contains(k) && !m_startups.contains(k); });
    for (const WindowInfo &w : std::as_const(m_windows))
        if (!m_runOrder.contains(w.appKey)) m_runOrder << w.appKey;
    for (const QString &k : std::as_const(m_startups))
        if (!m_runOrder.contains(k) && service(k)) m_runOrder << k;
    for (const QString &k : std::as_const(m_runOrder)) {
        if (placed.contains(k) || !service(k) || k == QLatin1String("app:cupertino-dock.desktop")) continue;
        if (!recents.contains(k)) recents.prepend(k);
    }
    recents.removeIf([&](const QString &k) { return placed.contains(k) || !service(k); });
    QStringList section, kept;
    int idle = 0;
    for (const QString &k : std::as_const(recents)) {
        if (!running.contains(k) && !m_runOrder.contains(k) && ++idle > MaxRecents) continue;
        kept << k;
    }
    if (kept != oldRecents) m_config->setRecents(kept);
    if (m_config->showRecents()) section = kept;
    for (const QString &k : std::as_const(m_runOrder))
        if (!section.contains(k) && !placed.contains(k)) section << k;
    if (!section.isEmpty() && m_config->showRecents() && !wanted.isEmpty())
        wanted << separator(QStringLiteral("sep:recent"));
    for (const QString &k : std::as_const(section)) wanted << appEntry(k);

    if (!wanted.isEmpty()) wanted << separator(QStringLiteral("sep:right"));
    for (const QString &path : m_config->folders()) {
        if (!QFileInfo(path).isDir()) continue;
        DockEntry e;
        e.key = QStringLiteral("dir:") + path;
        e.kind = QStringLiteral("folder");
        e.name = QFileInfo(path).fileName();
        e.icon = path == QStandardPaths::writableLocation(QStandardPaths::DownloadLocation) ? QStringLiteral("folder-download")
                                                                                            : QStringLiteral("folder");
        e.pinned = true;
        wanted << e;
    }
    if (!m_config->minimizeToApp()) {
        for (const WindowInfo &w : std::as_const(m_windows)) {
            if (!w.minimized) continue;
            DockEntry e = appEntry(w.appKey);
            e.key = QStringLiteral("win:") + w.uuid;
            e.kind = QStringLiteral("window");
            e.name = w.title;
            e.thumb = m_thumbs->source(w.uuid);
            e.running = e.launching = e.attention = false;
            e.badge.clear();
            e.progress = -1;
            wanted << e;
        }
    }
    DockEntry trash;
    trash.key = trash.kind = QStringLiteral("trash");
    trash.name = tr("Trash");
    trash.icon = m_trashFull ? QStringLiteral("user-trash-full") : QStringLiteral("user-trash");
    wanted << trash;

    apply(wanted);
    Q_EMIT windowsChanged();
}

void DockModel::apply(const QList<DockEntry> &wanted)
{
    // Rows that vanished stay, flagged as leaving, right after their old neighbour.
    QList<DockEntry> target = wanted;
    QString previous;
    for (const DockEntry &e : std::as_const(m_items)) {
        auto same = [&](const DockEntry &t) { return t.key == e.key; };
        if (std::none_of(wanted.begin(), wanted.end(), same)) {
            DockEntry gone = e;
            gone.leaving = true;
            const auto it = std::find_if(target.begin(), target.end(), [&](const DockEntry &t) { return t.key == previous; });
            target.insert(it == target.end() ? target.begin() : it + 1, gone);
        }
        previous = e.key;
    }

    bool moved = false;
    for (int i = 0; i < target.size(); ++i) {
        if (i < m_items.size() && m_items.at(i).key == target.at(i).key) continue;
        int from = -1;
        for (int j = i + 1; j < m_items.size(); ++j)
            if (m_items.at(j).key == target.at(i).key) { from = j; break; }
        if (from >= 0) {
            if (!moved) Q_EMIT aboutToReorder();
            moved = true;
            beginMoveRows({}, from, from, {}, i);
            m_items.move(from, i);
            endMoveRows();
        } else {
            beginInsertRows({}, i, i);
            m_items.insert(i, target.at(i));
            endInsertRows();
        }
    }
    for (int i = 0; i < target.size(); ++i) {
        if (m_items.at(i) == target.at(i)) continue;
        m_items[i] = target.at(i);
        Q_EMIT dataChanged(index(i), index(i));
    }
    if (moved) Q_EMIT reordered();
}

void DockModel::finishLeaving(const QString &key)
{
    for (int i = 0; i < m_items.size(); ++i) {
        if (m_items.at(i).key != key || !m_items.at(i).leaving) continue;
        beginRemoveRows({}, i, i);
        m_items.removeAt(i);
        endRemoveRows();
        return;
    }
}

void DockModel::launch(const QString &key, const QList<QUrl> &urls, const QString &action)
{
    const KService::Ptr s = service(key);
    if (!s) return;
    KIO::ApplicationLauncherJob *job = nullptr;
    if (!action.isEmpty()) {
        for (const KServiceAction &a : s->actions())
            if (a.name() == action) job = new KIO::ApplicationLauncherJob(a);
    }
    if (!job) job = new KIO::ApplicationLauncherJob(s);
    job->setUrls(urls);
    job->setUiDelegate(errorDialogs());
    connect(job, &KJob::result, this, [this, key](KJob *j) {
        if (j->error()) {
            m_launching.remove(key);
            scheduleRebuild();
        }
    });
    if (windowsOf(key).isEmpty()) {
        m_launching.insert(key, m_clock.elapsed() + LaunchTimeoutMs);
        scheduleRebuild();
    }
    job->start();
}

void DockModel::activate(const QString &key)
{
    if (key == QLatin1String("launchpad")) {
        QDBusConnection::sessionBus().asyncCall(QDBusMessage::createMethodCall(QStringLiteral("org.kde.plasmashell"), QStringLiteral("/PlasmaShell"),
                                                                              QStringLiteral("org.kde.PlasmaShell"), QStringLiteral("activateLauncherMenu")));
        return;
    }
    if (key == QLatin1String("trash")) {
        auto *job = new KIO::OpenUrlJob(QUrl(QStringLiteral("trash:/")), QStringLiteral("inode/directory"));
        job->setUiDelegate(errorDialogs());
        job->start();
        return;
    }
    if (key.startsWith(QLatin1String("dir:"))) {
        Q_EMIT openFolderRequested(key);
        return;
    }
    if (key.startsWith(QLatin1String("win:"))) {
        for (const WindowInfo &w : std::as_const(m_windows))
            if (w.uuid == key.mid(4)) return m_tasks->requestActivate(w.index);
        return;
    }
    const auto windows = windowsOf(key);
    if (windows.isEmpty()) return launch(key);
    // Already frontmost: the Mac Dock does nothing.
    if (std::any_of(windows.begin(), windows.end(), [](const WindowInfo &w) { return w.active; })) return;
    const auto shown = std::find_if(windows.begin(), windows.end(), [](const WindowInfo &w) { return !w.minimized; });
    m_tasks->requestActivate((shown != windows.end() ? *shown : windows.first()).index);
}

void DockModel::newInstance(const QString &key)
{
    if (key.startsWith(AppPrefix)) launch(key);
}

void DockModel::dragMove(int from, int to)
{
    if (from == to || from < 0 || to < 0 || from >= m_items.size() || to >= m_items.size()) return;
    m_dragging = true;
    Q_EMIT aboutToReorder();
    beginMoveRows({}, from, from, {}, to > from ? to + 1 : to);
    m_items.move(from, to);
    endMoveRows();
    Q_EMIT reordered();
}

// Everything left of the first separator is pinned; folders sit right of the last one.
void DockModel::commitOrder(const QString &dragged)
{
    m_dragging = false;
    QStringList pinned, folders;
    bool first = true;
    for (const DockEntry &e : std::as_const(m_items)) {
        if (e.kind == QLatin1String("separator") && !e.leaving) first = false;
        if (e.leaving) continue;
        if (first && e.kind == QLatin1String("launchpad")) pinned << e.key;
        if (first && e.kind == QLatin1String("app") && (e.pinned || e.key == dragged)) pinned << e.key.mid(AppPrefix.size());
        if (e.kind == QLatin1String("folder")) folders << e.key.mid(4);
    }
    m_config->setPinned(pinned);
    m_config->setFolders(folders);
    scheduleRebuild();
}

void DockModel::unpin(const QString &key)
{
    m_dragging = false;
    if (key.startsWith(QLatin1String("dir:"))) {
        QStringList l = m_config->folders();
        l.removeAll(key.mid(4));
        m_config->setFolders(l);
    } else {
        const QString id = key.startsWith(AppPrefix) ? key.mid(AppPrefix.size()) : key;
        QStringList l = m_config->pinned(), r = m_config->recents();
        l.removeAll(id);
        r.removeAll(key);
        m_config->setRecents(r);
        m_config->setPinned(l);
    }
    scheduleRebuild();
}

QString DockModel::autostartPath(const QString &storageId)
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation) + QStringLiteral("/autostart/") + storageId;
}

static QVariantMap item(const QString &id, const QString &text, bool checked = false)
{
    return {{QStringLiteral("id"), id}, {QStringLiteral("text"), text}, {QStringLiteral("checked"), checked}};
}

QVariantList DockModel::menu(const QString &key) const
{
    QVariantList m;
    auto line = [&m] { if (!m.isEmpty()) m << QVariantMap{{QStringLiteral("separator"), true}}; };
    auto sub = [](const QString &text, const QVariantList &items) {
        QVariantMap s = item(QString(), text);
        s.insert(QStringLiteral("items"), items);
        return s;
    };
    const DockEntry *e = find(key);
    if (!e) return m;

    if (e->kind == QLatin1String("separator")) {
        const QString pos = m_config->position(), hide = m_config->hiding();
        m << item(QStringLiteral("hide"), hide == QLatin1String("always") ? tr("Turn Hiding Off") : tr("Turn Hiding On"));
        m << item(QStringLiteral("magnify"), m_config->magnification() ? tr("Turn Magnification Off") : tr("Turn Magnification On"));
        m << sub(tr("Position on Screen"), {item(QStringLiteral("pos:left"), tr("Left"), pos == QLatin1String("left")),
                                            item(QStringLiteral("pos:bottom"), tr("Bottom"), pos == QLatin1String("bottom")),
                                            item(QStringLiteral("pos:right"), tr("Right"), pos == QLatin1String("right"))});
        line();
        m << item(QStringLiteral("settings"), tr("Dock Settings…"));
        return m;
    }
    if (e->kind == QLatin1String("trash")) {
        m << item(QStringLiteral("open"), tr("Open"));
        if (m_trashFull) {
            line();
            m << item(QStringLiteral("empty"), tr("Empty Trash…"));
        }
        return m;
    }
    if (e->kind == QLatin1String("launchpad")) {
        m << item(QStringLiteral("open"), tr("Open"));
        line();
        m << item(QStringLiteral("unpin"), tr("Remove from Dock"));
        return m;
    }
    if (e->kind == QLatin1String("window")) {
        m << item(QStringLiteral("open"), tr("Open"));
        m << item(QStringLiteral("close"), tr("Close Window"));
        return m;
    }
    if (e->kind == QLatin1String("folder")) {
        const QString path = key.mid(4);
        const QString sort = m_config->folderOption(path, QStringLiteral("sort"), QStringLiteral("date"));
        const QString view = m_config->folderOption(path, QStringLiteral("view"), QStringLiteral("auto"));
        m << sub(tr("Sort by"), {item(QStringLiteral("sort:name"), tr("Name"), sort == QLatin1String("name")),
                                 item(QStringLiteral("sort:date"), tr("Date Added"), sort == QLatin1String("date")),
                                 item(QStringLiteral("sort:kind"), tr("Kind"), sort == QLatin1String("kind"))});
        m << sub(tr("View content as"), {item(QStringLiteral("view:fan"), tr("Fan"), view == QLatin1String("fan")),
                                         item(QStringLiteral("view:grid"), tr("Grid"), view == QLatin1String("grid")),
                                         item(QStringLiteral("view:auto"), tr("Automatic"), view == QLatin1String("auto"))});
        line();
        m << item(QStringLiteral("unpin"), tr("Remove from Dock"));
        m << item(QStringLiteral("reveal"), tr("Open “%1”").arg(e->name));
        return m;
    }

    const auto windows = windowsOf(key);
    for (const WindowInfo &w : windows) {
        QVariantMap i = item(QStringLiteral("win:") + w.uuid, w.title.isEmpty() ? e->name : w.title, w.active);
        i.insert(QStringLiteral("diamond"), w.minimized);
        m << i;
    }
    const KService::Ptr s = service(key);
    if (s) {
        bool first = true;
        for (const KServiceAction &a : s->actions()) {
            if (a.isSeparator() || a.noDisplay() || a.text().isEmpty()) continue;
            if (first) line();
            first = false;
            m << item(QStringLiteral("action:") + a.name(), a.text());
        }
        line();
        m << sub(tr("Options"), {item(e->pinned ? QStringLiteral("unpin") : QStringLiteral("pin"), e->pinned ? tr("Remove from Dock") : tr("Keep in Dock")),
                                 item(QStringLiteral("login"), tr("Open at Login"), QFileInfo::exists(autostartPath(s->storageId()))),
                                 item(QStringLiteral("finder"), tr("Show in File Manager"))});
    }
    line();
    if (windows.isEmpty()) {
        if (!e->pinned) m << item(QStringLiteral("unpin"), tr("Remove from Dock"));
        m << item(QStringLiteral("open"), tr("Open"));
        return m;
    }
    m << item(QStringLiteral("expose"), tr("Show All Windows"));
    m << item(QStringLiteral("hideapp"), tr("Hide"));
    QVariantMap quit = item(QStringLiteral("quit"), tr("Quit"));
    quit.insert(QStringLiteral("alternate"), item(QStringLiteral("kill"), tr("Force Quit"))); // shown while Alt is held
    m << quit;
    return m;
}

void DockModel::menuAction(const QString &key, const QString &id)
{
    const QString arg = id.section(QLatin1Char(':'), 1);
    const auto windows = windowsOf(key);
    const KService::Ptr s = service(key);

    if (id == QLatin1String("open")) activate(key);
    else if (id.startsWith(QLatin1String("win:"))) activate(id);
    else if (id.startsWith(QLatin1String("action:"))) launch(key, {}, arg);
    else if (id == QLatin1String("hide")) m_config->setHiding(m_config->hiding() == QLatin1String("always") ? QStringLiteral("never") : QStringLiteral("always"));
    else if (id == QLatin1String("magnify")) m_config->setMagnification(!m_config->magnification());
    else if (id.startsWith(QLatin1String("pos:"))) m_config->setPosition(arg);
    else if (id == QLatin1String("settings")) Q_EMIT settingsRequested();
    else if (id == QLatin1String("empty")) Q_EMIT emptyTrashRequested();
    else if (id.startsWith(QLatin1String("sort:"))) m_config->setFolderOption(key.mid(4), QStringLiteral("sort"), arg);
    else if (id.startsWith(QLatin1String("view:"))) m_config->setFolderOption(key.mid(4), QStringLiteral("view"), arg);
    else if (id == QLatin1String("unpin")) unpin(key);
    else if (id == QLatin1String("pin")) m_config->setPinned(m_config->pinned() << key.mid(AppPrefix.size()));
    else if (id == QLatin1String("reveal")) {
        auto *job = new KIO::OpenUrlJob(QUrl::fromLocalFile(key.mid(4)), QStringLiteral("inode/directory"));
        job->setUiDelegate(errorDialogs());
        job->start();
    } else if (id == QLatin1String("finder") && s) {
        const QString path = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, s->storageId());
        KIO::highlightInFileManager({QUrl::fromLocalFile(path.isEmpty() ? s->entryPath() : path)});
    } else if (id == QLatin1String("login") && s) {
        const QString link = autostartPath(s->storageId());
        if (QFileInfo::exists(link)) {
            // Only undo entries made here (symlinks); a hand-written file goes to the trash instead.
            if (QFileInfo(link).isSymLink()) QFile::remove(link);
            else QFile::moveToTrash(link);
        } else {
            QDir().mkpath(QFileInfo(link).path());
            const QString path = QStandardPaths::locate(QStandardPaths::ApplicationsLocation, s->storageId());
            QFile::link(path.isEmpty() ? s->entryPath() : path, link);
        }
    } else if (id == QLatin1String("close")) {
        for (const WindowInfo &w : std::as_const(m_windows))
            if (QStringLiteral("win:") + w.uuid == key) return m_tasks->requestClose(w.index);
    } else if (id == QLatin1String("quit")) {
        for (const WindowInfo &w : windows) m_tasks->requestClose(w.index);
    } else if (id == QLatin1String("kill")) {
        QSet<qint64> pids;
        for (const WindowInfo &w : windows) if (w.pid > 1) pids << w.pid;
        for (qint64 p : std::as_const(pids)) ::kill(pid_t(p), SIGKILL);
    } else if (id == QLatin1String("hideapp")) {
        for (const WindowInfo &w : windows) if (!w.minimized) m_tasks->requestToggleMinimized(w.index);
    } else if (id == QLatin1String("expose")) {
        QStringList ids;
        for (const WindowInfo &w : windows) ids << w.uuid;
        auto msg = QDBusMessage::createMethodCall(QStringLiteral("org.kde.KWin"), QStringLiteral("/org/kde/KWin/Effect/WindowView1"),
                                                  QStringLiteral("org.kde.KWin.Effect.WindowView1"), QStringLiteral("activate"));
        msg << ids;
        QDBusConnection::sessionBus().asyncCall(msg);
    }
}

// Files dropped on a tile: open with the app, move into the folder, or trash.
bool DockModel::dropUrls(const QString &key, const QList<QUrl> &urls)
{
    if (urls.isEmpty()) return false;
    if (key == QLatin1String("trash")) {
        using Ask = KIO::AskUserActionInterface;
        auto *job = new KIO::DeleteOrTrashJob(urls, Ask::Trash, Ask::DefaultConfirmation, this);
        job->start();
        return true;
    }
    if (key.startsWith(QLatin1String("dir:"))) {
        auto *job = KIO::move(urls, QUrl::fromLocalFile(key.mid(4)));
        job->setUiDelegate(errorDialogs());
        return true;
    }
    if (key.startsWith(AppPrefix)) {
        launch(key, urls);
        return true;
    }
    return false;
}

// .desktop files become pinned apps, folders become stacks.
void DockModel::addUrls(const QList<QUrl> &urls, int beforeRow)
{
    QStringList pinned = m_config->pinned(), folders = m_config->folders();
    QString before;
    for (int i = qMax(0, beforeRow); i < m_items.size() && before.isEmpty(); ++i)
        if (m_items.at(i).pinned && m_items.at(i).kind != QLatin1String("folder"))
            before = m_items.at(i).key.startsWith(AppPrefix) ? m_items.at(i).key.mid(AppPrefix.size()) : m_items.at(i).key;
    for (const QUrl &u : urls) {
        QString id;
        if (u.scheme() == QLatin1String("applications")) id = u.path();
        else if (u.isLocalFile() && u.path().endsWith(QLatin1String(".desktop"))) {
            if (const auto s = KService::serviceByDesktopPath(u.toLocalFile())) id = s->storageId();
            else if (const auto s = KService::serviceByStorageId(u.fileName())) id = s->storageId();
        } else if (u.isLocalFile() && QFileInfo(u.toLocalFile()).isDir()) {
            const QString p = QDir::cleanPath(u.toLocalFile());
            if (!folders.contains(p)) folders << p;
        }
        if (id.isEmpty() || !KService::serviceByStorageId(id)) continue;
        pinned.removeAll(id);
        const int at = pinned.indexOf(before);
        pinned.insert(at < 0 ? pinned.size() : at, id);
    }
    m_config->setPinned(pinned);
    m_config->setFolders(folders);
}

QStringList DockModel::visibleWindows() const
{
    QStringList l;
    for (const WindowInfo &w : m_windows) if (!w.minimized) l << w.uuid;
    return l;
}

QString DockModel::appKeyOf(const QString &uuid) const
{
    for (const WindowInfo &w : m_windows) if (w.uuid == uuid) return w.appKey;
    return {};
}

// Tells KWin where a window minimizes to; its minimize effect animates to this rect.
void DockModel::publishWindow(const QString &uuid, const QRect &rect, QQuickItem *item)
{
    for (const WindowInfo &w : std::as_const(m_windows))
        if (w.uuid == uuid && w.index.isValid()) return m_tasks->requestPublishDelegateGeometry(w.index, rect, item);
}

bool DockModel::overlapsWindow(const QRect &r) const
{
    return std::any_of(m_windows.begin(), m_windows.end(), [&](const WindowInfo &w) { return !w.minimized && w.geometry.intersects(r); });
}

void DockModel::setTrashFull(bool full)
{
    if (full == m_trashFull) return;
    m_trashFull = full;
    scheduleRebuild();
}
