#pragma once

#include <QObject>

class KStatusNotifierItem;
class QAction;

class TrayController : public QObject
{
    Q_OBJECT

public:
    explicit TrayController(bool enabled, QObject *parent = nullptr);
    bool available() const { return m_available; }
    void setWindowShown(bool shown);
    QString activationToken() const;

signals:
    void availabilityChanged();
    void primaryAction();
    void openRequested();
    void toggleRequested();
    void settingsRequested();
    void quitRequested();

private slots:
    void refreshAvailability();

private:
    KStatusNotifierItem *m_item = nullptr;
    QAction *m_toggle = nullptr;
    bool m_available = false;
};
