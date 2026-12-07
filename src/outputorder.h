#pragma once
#include <QObject>
#include <QStringList>

struct kde_output_order_v1;

// KDE's display priority. QGuiApplication::primaryScreen() is only the first-announced output on Wayland.
class OutputOrder : public QObject
{
    Q_OBJECT
public:
    explicit OutputOrder(QObject *parent = nullptr);
    ~OutputOrder() override;
    QStringList names() const { return m_names; }
    // Called from the Wayland listeners
    void bind(kde_output_order_v1 *order);
    void append(const QString &name) { m_pending << name; }
    void commit();
Q_SIGNALS:
    void changed();
private:
    kde_output_order_v1 *m_order = nullptr;
    QStringList m_names, m_pending;
};
