#include "backend.h"
#include "config.h"
#include "dockmodel.h"
#include "outputorder.h"

#include <KCoreDirLister>
#include <KIO/DeleteOrTrashJob>
#include <KIO/JobUiDelegateFactory>
#include <KIO/OpenUrlJob>
#include <KWindowEffects>
#include <LayerShellQt/window.h>
#include <QGuiApplication>
#include <QRasterWindow>
#include <QScreen>
#include <QStyleHints>
#include <cmath>

using LayerWindow = LayerShellQt::Window;

Backend::Backend(Config *config, DockModel *model, QObject *parent)
    : QObject(parent)
    , m_config(config)
    , m_model(model)
    , m_trash(new KCoreDirLister(this))
    , m_order(new OutputOrder(this))
{
    connect(m_order, &OutputOrder::changed, this, &Backend::screenSwitched, Qt::QueuedConnection);
    connect(qGuiApp->styleHints(), &QStyleHints::colorSchemeChanged, this, &Backend::darkChanged);
    connect(m_config, &Config::changed, this, &Backend::darkChanged);
    for (auto sig : {&QGuiApplication::screenAdded, &QGuiApplication::screenRemoved, &QGuiApplication::primaryScreenChanged}) {
        connect(qGuiApp, sig, this, [this] {
            Q_EMIT screensChanged();
            Q_EMIT screenSwitched();
        }, Qt::QueuedConnection);
    }

    auto sync = [this] { m_model->setTrashFull(!m_trash->items().isEmpty()); };
    connect(m_trash, &KCoreDirLister::completed, this, sync);
    connect(m_trash, &KCoreDirLister::itemsAdded, this, sync);
    connect(m_trash, &KCoreDirLister::itemsDeleted, this, sync);
    connect(m_trash, &KCoreDirLister::clear, this, sync);
    m_trash->openUrl(QUrl(QStringLiteral("trash:/")));
    connect(m_model, &DockModel::emptyTrashRequested, this, &Backend::emptyTrash);
}

Backend::~Backend() = default;

bool Backend::dark() const
{
    const QString a = m_config->appearance();
    if (a == QLatin1String("auto")) return qGuiApp->styleHints()->colorScheme() != Qt::ColorScheme::Light;
    return a == QLatin1String("dark");
}

QStringList Backend::screens() const
{
    QStringList l;
    for (QScreen *s : qGuiApp->screens()) l << s->name();
    return l;
}

QScreen *Backend::targetScreen() const
{
    for (const QString &name : QStringList{m_config->screenName()} + m_order->names())
        for (QScreen *s : qGuiApp->screens())
            if (s->name() == name) return s;
    return qGuiApp->primaryScreen();
}

void Backend::setupLayer(QQuickWindow *w, const QString &role)
{
    QScreen *screen = targetScreen();
    w->setScreen(screen);
    LayerWindow *l = LayerWindow::get(w);
    l->setScreen(screen);
    l->setCloseOnDismissed(false);
    l->setKeyboardInteractivity(LayerWindow::KeyboardInteractivityNone);
    if (role == QLatin1String("dock")) {
        l->setScope(QStringLiteral("dock"));
        l->setLayer(LayerWindow::LayerTop);
        l->setExclusiveZone(-1);
    } else {
        l->setScope(QStringLiteral("cupertino-") + role);
        l->setLayer(LayerWindow::LayerOverlay);
        l->setExclusiveZone(-1);
        l->setAnchors({LayerWindow::AnchorTop, LayerWindow::AnchorBottom, LayerWindow::AnchorLeft, LayerWindow::AnchorRight});
        w->resize(screen->size());
        if (role == QLatin1String("overlay")) l->setKeyboardInteractivity(LayerWindow::KeyboardInteractivityOnDemand);
    }
}

static LayerWindow::Anchor edgeAnchor(const QString &edge)
{
    return edge == QLatin1String("left") ? LayerWindow::AnchorLeft
        : edge == QLatin1String("right") ? LayerWindow::AnchorRight
                                         : LayerWindow::AnchorBottom;
}

static LayerWindow::Anchors edgeAnchors(const QString &edge)
{
    if (edge == QLatin1String("bottom")) return {LayerWindow::AnchorBottom, LayerWindow::AnchorLeft, LayerWindow::AnchorRight};
    return LayerWindow::Anchors{LayerWindow::AnchorTop, LayerWindow::AnchorBottom} | edgeAnchor(edge);
}

void Backend::placeDock(QQuickWindow *w, const QString &edge, int thickness)
{
    LayerWindow::get(w)->setAnchors(edgeAnchors(edge));
    const QSize s = targetScreen()->size();
    w->resize(edge == QLatin1String("bottom") ? QSize(s.width(), thickness) : QSize(thickness, s.height()));
}

// A separate raster window: Qt Quick would redraw it on every animation frame,
// and the dock surface itself must ignore other panels' zones to keep its coordinates fixed.
void Backend::reserveEdge(const QString &edge, int zone)
{
    QScreen *screen = targetScreen();
    if (m_strut && m_strut->screen() != screen) m_strut.reset();
    if (zone <= 0) {
        m_strut.reset();
        return;
    }
    const bool fresh = !m_strut;
    if (fresh) {
        m_strut = std::make_unique<QRasterWindow>();
        QSurfaceFormat f;
        f.setAlphaBufferSize(8);
        m_strut->setFormat(f);
        m_strut->setFlags(Qt::FramelessWindowHint | Qt::WindowTransparentForInput);
        m_strut->setScreen(screen);
    }
    LayerWindow *l = LayerWindow::get(m_strut.get());
    if (fresh) {
        l->setScreen(screen);
        l->setScope(QStringLiteral("dock"));
        l->setLayer(LayerWindow::LayerBottom);
        l->setKeyboardInteractivity(LayerWindow::KeyboardInteractivityNone);
        l->setCloseOnDismissed(false);
    }
    l->setAnchors(edgeAnchors(edge));
    l->setExclusiveEdge(edgeAnchor(edge));
    l->setExclusiveZone(zone);
    const QSize s = screen->size();
    m_strut->resize(edge == QLatin1String("bottom") ? QSize(s.width(), 1) : QSize(1, s.height()));
    if (fresh) m_strut->show();
    else m_strut->requestUpdate();
}

void Backend::setBlur(QQuickWindow *w, const QVariantList &shapes)
{
    if (!w) return;
    QRegion region;
    for (int i = 0; i + 4 < shapes.size(); i += 5) {
        const double x = shapes[i].toDouble(), y = shapes[i + 1].toDouble();
        const double ww = shapes[i + 2].toDouble(), h = shapes[i + 3].toDouble(), r = shapes[i + 4].toDouble();
        if (r < 0) {
            for (int dy = -int(ww); dy <= int(ww); ++dy) {
                const int half = int(ww) - std::abs(dy);
                if (half > 0) region += QRect(qRound(x) - half, qRound(y) + dy, half * 2, 1);
            }
            continue;
        }
        // Stay a hair inside the painted edge so blur never leaks past the antialiased rim.
        const QRect box = QRectF(x, y, ww, h).toRect();
        const int n = qMin(int(std::ceil(r)), box.height() / 2);
        region += box.adjusted(0, n, 0, -n);
        for (int row = 0; row < n; ++row) {
            const double t = (r - row - 0.5) / r;
            const int in = int(std::ceil(r * (1 - std::pow(1 - std::pow(qBound(0.0, t, 1.0), 2.4), 1 / 2.4))));
            region += QRect(box.x() + in, box.y() + row, box.width() - 2 * in, 1);
            region += QRect(box.x() + in, box.bottom() - row, box.width() - 2 * in, 1);
        }
    }
    auto it = m_blur.find(w);
    if (it != m_blur.end() && *it == region) return;
    if (it == m_blur.end()) connect(w, &QObject::destroyed, this, [this, w] { m_blur.remove(w); });
    m_blur.insert(w, region);
    KWindowEffects::enableBlurBehind(w, !region.isEmpty(), region);
    KWindowEffects::enableBackgroundContrast(w, !region.isEmpty(), 1.0, 1.0, 1.6, region);
    w->update(); // the regions are double-buffered: they need one more surface commit
}

void Backend::setInput(QQuickWindow *w, const QRect &r)
{
    // An empty QRegion means "no mask", so park the input region outside the surface instead.
    w->setMask(r.isEmpty() ? QRegion(-10, -10, 1, 1) : QRegion(r));
}

void Backend::openFile(const QString &path)
{
    auto *job = new KIO::OpenUrlJob(QUrl::fromLocalFile(path));
    job->setUiDelegate(KIO::createDefaultJobUiDelegate(KJobUiDelegate::AutoHandlingEnabled, nullptr));
    job->start();
}

void Backend::emptyTrash()
{
    using Ask = KIO::AskUserActionInterface;
    auto *job = new KIO::DeleteOrTrashJob({}, Ask::EmptyTrash, Ask::ForceConfirmation, this);
    job->start();
}

bool Backend::altHeld() const
{
    return QGuiApplication::queryKeyboardModifiers() & Qt::AltModifier;
}
