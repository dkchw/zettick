#pragma once

#include <QObject>

class KConfigGroup;

class AppSettings : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString directory READ directory NOTIFY directoryChanged)
    Q_PROPERTY(qreal systemFontSize READ systemFontSize CONSTANT)
    Q_PROPERTY(int noteSize MEMBER m_noteSize NOTIFY appearanceChanged)
    Q_PROPERTY(int interfaceSize MEMBER m_interfaceSize NOTIFY appearanceChanged)
    Q_PROPERTY(int monoSize MEMBER m_monoSize NOTIFY appearanceChanged)
    Q_PROPERTY(bool wrapText MEMBER m_wrapText NOTIFY appearanceChanged)
    Q_PROPERTY(bool wrapCompanion MEMBER m_wrapCompanion NOTIFY appearanceChanged)
    Q_PROPERTY(bool managed READ managed CONSTANT)
    Q_PROPERTY(bool autostartManaged READ autostartManaged CONSTANT)
    Q_PROPERTY(bool autostart READ autostart NOTIFY lifecycleChanged)
    Q_PROPERTY(bool trayEnabled MEMBER m_trayEnabled NOTIFY lifecycleChanged)
    Q_PROPERTY(QString startupAction MEMBER m_startupAction NOTIFY lifecycleChanged)
    Q_PROPERTY(QString closeAction MEMBER m_closeAction NOTIFY lifecycleChanged)
    Q_PROPERTY(QString minimizeAction MEMBER m_minimizeAction NOTIFY lifecycleChanged)
    Q_PROPERTY(QString primaryAction MEMBER m_primaryAction NOTIFY lifecycleChanged)

public:
    AppSettings(const QString &directory, const KConfigGroup &appearance,
                const KConfigGroup &general, const KConfigGroup &tray);
    static QString settingsPath();
    qreal systemFontSize() const;
    QString directory() const { return m_directory; }
    bool managed() const;
    bool autostartManaged() const;
    bool autostart() const;
    Q_INVOKABLE QString saveAppearance(int noteSize, int interfaceSize, int monoSize, bool wrapText, bool wrapCompanion);
    Q_INVOKABLE QString saveDirectory(const QString &input);
    Q_INVOKABLE QString saveLifecycle(bool trayEnabled, const QString &startup, const QString &close,
                                    const QString &minimize, const QString &primary);
    Q_INVOKABLE QString setAutostart(bool enabled);

signals:
    void directoryChanged();
    void appearanceChanged();
    void lifecycleChanged();

private:
    QString m_directory;
    int m_noteSize;
    int m_interfaceSize;
    int m_monoSize;
    bool m_wrapText;
    bool m_wrapCompanion;
    bool m_trayEnabled;
    QString m_startupAction;
    QString m_closeAction;
    QString m_minimizeAction;
    QString m_primaryAction;
};
