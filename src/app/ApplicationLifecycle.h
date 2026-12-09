#pragma once

#include <QObject>

class Note;
class TrayController;
class QWindow;

class ApplicationLifecycle : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString legacyDraft MEMBER m_legacyDraft CONSTANT)

public:
    ApplicationLifecycle(Note &note, Note &additional, TrayController &tray, QString legacyDraft,
                         QString closeAction, QString minimizeAction, QString clickAction);
    void attach(QWindow *window);
    void startup(const QString &command, const QString &startupAction, bool previousVisible, const QString &token);
    void command(const QString &command, const QString &token, QString &response);
    Q_INVOKABLE void requestClose();
    Q_INVOKABLE void hideToTray();
    Q_INVOKABLE void quit();
    Q_INVOKABLE void quitWithDrafts();
    bool shown() const;
    bool flush();

private:
    void show(const QString &token = {}, bool activate = true);
    void toggle(const QString &token);
    void openSettings(const QString &token = {});
    bool draftsPreserved() const;

    Note &m_note;
    Note &m_additional;
    TrayController &m_tray;
    QWindow *m_window = nullptr;
    QString m_legacyDraft;
    QString m_closeAction;
    QString m_minimizeAction;
    QString m_clickAction;
};
