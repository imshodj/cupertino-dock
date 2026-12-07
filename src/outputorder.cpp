#include "outputorder.h"
#include "kde-output-order-v1-client.h"
#include <QGuiApplication>
#include <cstring>

static void onOutput(void *d, kde_output_order_v1 *, const char *name) { static_cast<OutputOrder *>(d)->append(QString::fromUtf8(name)); }
static void onDone(void *d, kde_output_order_v1 *) { static_cast<OutputOrder *>(d)->commit(); }
static const kde_output_order_v1_listener orderListener{onOutput, onDone};

static void onGlobal(void *d, wl_registry *r, uint32_t id, const char *interface, uint32_t)
{
    if (!std::strcmp(interface, kde_output_order_v1_interface.name))
        static_cast<OutputOrder *>(d)->bind(static_cast<kde_output_order_v1 *>(wl_registry_bind(r, id, &kde_output_order_v1_interface, 1)));
}
static void onGlobalRemove(void *, wl_registry *, uint32_t) {}
static const wl_registry_listener registryListener{onGlobal, onGlobalRemove};

OutputOrder::OutputOrder(QObject *parent)
    : QObject(parent)
{
    auto *app = qGuiApp->nativeInterface<QNativeInterface::QWaylandApplication>();
    if (!app) return;
    wl_registry *registry = wl_display_get_registry(app->display());
    wl_registry_add_listener(registry, &registryListener, this);
    wl_display_roundtrip(app->display()); // globals
    wl_display_roundtrip(app->display()); // first order
    wl_registry_destroy(registry);
}

OutputOrder::~OutputOrder()
{
    if (m_order) kde_output_order_v1_destroy(m_order);
}

void OutputOrder::bind(kde_output_order_v1 *order)
{
    m_order = order;
    kde_output_order_v1_add_listener(order, &orderListener, this);
}

void OutputOrder::commit()
{
    const bool same = m_pending == m_names;
    m_names = std::exchange(m_pending, {});
    if (!same) Q_EMIT changed();
}
