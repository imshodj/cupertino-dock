#pragma once
#include <QObject>
#include <QSettings>
#include <QStringList>
#include <QVariantMap>

// Persistent settings, stored in ~/.config/cupertino-dockrc.
class Config : public QObject
{
    Q_OBJECT
#define OPT(type, name, setter) Q_PROPERTY(type name READ name WRITE setter NOTIFY changed)
    OPT(QString, position, setPosition)       // bottom | left | right
    OPT(int, tileSize, setTileSize)           // resting icon size
    OPT(bool, magnification, setMagnification)
    OPT(int, magnifiedSize, setMagnifiedSize) // icon size under the pointer
    OPT(QString, hiding, setHiding)           // never | always | dodge
    OPT(bool, minimizeToApp, setMinimizeToApp)
    OPT(bool, animateOpening, setAnimateOpening)
    OPT(bool, showIndicators, setShowIndicators)
    OPT(bool, showRecents, setShowRecents)
    OPT(QString, appearance, setAppearance)   // auto | light | dark
    OPT(QString, screenName, setScreenName)   // empty = primary
#undef OPT
public:
    explicit Config(QObject *parent = nullptr);

#define DEF(type, name, setter, key, fallback)                                          \
    type name() const { return m_s.value(QStringLiteral(key), fallback).value<type>(); } \
    void setter(const type &v)                                                           \
    {                                                                                    \
        if (v == name()) return;                                                         \
        m_s.setValue(QStringLiteral(key), v);                                            \
        Q_EMIT changed();                                                                \
    }
    DEF(QString, position, setPosition, "position", QStringLiteral("bottom"))
    DEF(bool, magnification, setMagnification, "magnification", true)
    DEF(QString, hiding, setHiding, "hiding", QStringLiteral("never"))
    DEF(bool, minimizeToApp, setMinimizeToApp, "minimizeToApp", false)
    DEF(bool, animateOpening, setAnimateOpening, "animateOpening", true)
    DEF(bool, showIndicators, setShowIndicators, "showIndicators", true)
    DEF(bool, showRecents, setShowRecents, "showRecents", true)
    DEF(QString, appearance, setAppearance, "appearance", QStringLiteral("auto"))
    DEF(QString, screenName, setScreenName, "screenName", QString())
#undef DEF
    // Clamped: a hand-edited file must not produce a zero or giant surface.
    int tileSize() const { return qBound(24, m_s.value(QStringLiteral("tileSize"), 56).toInt(), 128); }
    void setTileSize(int v) { store(QStringLiteral("tileSize"), qBound(24, v, 128), tileSize()); }
    int magnifiedSize() const { return qBound(24, m_s.value(QStringLiteral("magnifiedSize"), 100).toInt(), 160); }
    void setMagnifiedSize(int v) { store(QStringLiteral("magnifiedSize"), qBound(24, v, 160), magnifiedSize()); }

    QStringList pinned() const { return m_s.value(QStringLiteral("pinned")).toStringList(); }
    void setPinned(const QStringList &l);
    QStringList folders() const { return m_s.value(QStringLiteral("folders")).toStringList(); }
    void setFolders(const QStringList &l);
    QStringList recents() const { return m_s.value(QStringLiteral("recents")).toStringList(); }
    void setRecents(const QStringList &l) { m_s.setValue(QStringLiteral("recents"), l); }

    Q_INVOKABLE QString folderOption(const QString &path, const QString &name, const QString &fallback) const;
    Q_INVOKABLE void setFolderOption(const QString &path, const QString &name, const QString &value);

Q_SIGNALS:
    void changed();
    void itemsChanged();

private:
    void store(const QString &key, int v, int old);
    QStringList importPlasmaLaunchers() const;
    QSettings m_s;
};
