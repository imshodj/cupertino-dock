#pragma once
#include <QObject>
#include <QPointer>
#include <QQuickWindow>
#include <QVariantList>
#include <memory>

class Config;
class DockModel;
class OutputOrder;
class KCoreDirLister;

// Window-system glue used from QML: layer-shell roles, blur, input regions, trash.
class Backend : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool dark READ dark NOTIFY darkChanged)
    Q_PROPERTY(QStringList screens READ screens NOTIFY screensChanged)
public:
    Backend(Config *config, DockModel *model, QObject *parent = nullptr);
    ~Backend() override;
    bool dark() const;
    QStringList screens() const;

    // role: dock | overlay | ghost
    Q_INVOKABLE void setupLayer(QQuickWindow *w, const QString &role);
    Q_INVOKABLE void placeDock(QQuickWindow *w, const QString &edge, int thickness);
    // Reserves the screen edge so maximized windows stop at the dock. zone 0 releases it.
    Q_INVOKABLE void reserveEdge(const QString &edge, int zone);
    // shapes: flat [x, y, w, h, radius, ...]; radius < 0 is a diamond (tooltip tail) centred on x, y.
    Q_INVOKABLE void setBlur(QQuickWindow *w, const QVariantList &shapes);
    Q_INVOKABLE void setInput(QQuickWindow *w, const QRect &r);
    Q_INVOKABLE void openFile(const QString &path);
    Q_INVOKABLE void emptyTrash();
    // Only reliable while one of our windows has keyboard focus.
    Q_INVOKABLE bool altHeld() const;
    QScreen *targetScreen() const;

Q_SIGNALS:
    void darkChanged();
    void screensChanged();
    void screenSwitched();

private:
    Config *m_config;
    DockModel *m_model;
    KCoreDirLister *m_trash;
    OutputOrder *m_order;
    std::unique_ptr<QWindow> m_strut;
    QHash<QQuickWindow *, QRegion> m_blur;
};
