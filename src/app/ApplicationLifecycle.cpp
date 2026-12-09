#include "ApplicationLifecycle.h"
#include "TrayController.h"
#include "storage/Note.h"

#include <KWindowSystem>
#include <QGuiApplication>
#include <QPalette>
#include <QWindow>

ApplicationLifecycle::ApplicationLifecycle(Note &note, Note &additional, TrayController &tray,
                                           QString legacyDraft, QString closeAction,
                                           QString minimizeAction, QString clickAction)
    : m_note(note), m_additional(additional), m_tray(tray), m_legacyDraft(std::move(legacyDraft))
    , m_closeAction(std::move(closeAction)), m_minimizeAction(std::move(minimizeAction))
    , m_clickAction(std::move(clickAction))
{
    connect(&tray, &TrayController::availabilityChanged, this, [this] {
        if (m_window && !m_tray.available() && !m_window->isVisible()) {
            show({}, false);
        }
    });
    connect(&tray, &TrayController::openRequested, this, [this] { show(m_tray.activationToken()); });
    connect(&tray, &TrayController::toggleRequested, this, [this] { toggle(m_tray.activationToken()); });
    connect(&tray, &TrayController::primaryAction, this, [this] {
        if (m_clickAction == "show") {
            show(m_tray.activationToken());
        } else {
            toggle(m_tray.activationToken());
        }
    });
    connect(&tray, &TrayController::settingsRequested, this, [this] { openSettings(m_tray.activationToken()); });
    connect(&tray, &TrayController::quitRequested, this, &ApplicationLifecycle::quit);
}

void ApplicationLifecycle::attach(QWindow *window)
{
    m_window = window;
    connect(window, &QWindow::visibleChanged, this, [this] { m_tray.setWindowShown(shown()); });
    connect(window, &QWindow::windowStateChanged, this, [this](Qt::WindowState state) {
        if (state == Qt::WindowMinimized && m_minimizeAction == "tray" && m_tray.available()) {
            hideToTray();
        }
        m_tray.setWindowShown(shown());
    });
}

void ApplicationLifecycle::startup(const QString &command, const QString &startupAction, bool previousVisible,
                                   const QString &token)
{
    const bool login = command == "autostart";
    const bool background = command == "background" || (login && (startupAction == "tray"
        || (startupAction == "restore" && !previousVisible)));
    if (!background || !m_tray.available()) {
        show(token, !login && !background);
    }
}

bool ApplicationLifecycle::shown() const
{
    return m_window && m_window->isVisible() && m_window->windowState() != Qt::WindowMinimized;
}

void ApplicationLifecycle::command(const QString &name, const QString &token, QString &response)
{
    if (name == "show") {
        show(token);
    } else if (name == "hide") {
        hideToTray();
    } else if (name == "toggle") {
        toggle(token);
    } else if (name == "quit") {
        // Reply to the secondary instance before leaving the event loop.
        QMetaObject::invokeMethod(this, &ApplicationLifecycle::quit, Qt::QueuedConnection);
    } else if (name == "diagnostics") {
        response = QString("platform=%1\nwindowVisible=%2\ntrayAvailable=%3\nwindowSize=%4x%5\nmode=%6")
            .arg(QGuiApplication::platformName(), shown() ? "true" : "false",
                 m_tray.available() ? "true" : "false")
            .arg(m_window->width()).arg(m_window->height()).arg(m_window->property("mode").toInt());
        response += QString("\nwindowActive=%1\nscale=%2\nviewColor=%3")
            .arg(m_window->isActive() ? "true" : "false").arg(m_window->devicePixelRatio())
            .arg(QGuiApplication::palette().color(QPalette::Base).name());
    } else {
        response = tr("Command unavailable in this version.");
    }
}

void ApplicationLifecycle::show(const QString &token, bool activate)
{
    if (!token.isEmpty()) {
        KWindowSystem::setCurrentXdgActivationToken(token);
    }
    if (m_window->windowState() == Qt::WindowMinimized) {
        m_window->setWindowState(Qt::WindowNoState);
    }
    m_window->show();
    if (activate) {
        KWindowSystem::activateWindow(m_window);
    }
}

void ApplicationLifecycle::toggle(const QString &token)
{
    if (shown()) {
        hideToTray();
    } else {
        show(token);
    }
}

void ApplicationLifecycle::openSettings(const QString &token)
{
    show(token);
    QMetaObject::invokeMethod(m_window, "openSettings");
}

bool ApplicationLifecycle::flush()
{
    const bool noteSaved = m_note.flush();
    const bool additionalSaved = m_additional.flush();
    return noteSaved && additionalSaved;
}

bool ApplicationLifecycle::draftsPreserved() const
{
    return (!m_note.dirty() || m_note.hasRecoveryDraft())
        && (!m_additional.dirty() || m_additional.hasRecoveryDraft());
}

void ApplicationLifecycle::hideToTray()
{
    if (!m_tray.available()) {
        m_window->showMinimized();
    } else if (flush()) {
        m_window->hide();
    } else {
        show({}, false);
    }
}

void ApplicationLifecycle::requestClose()
{
    if (m_tray.available() && m_closeAction == "tray") {
        hideToTray();
    } else if (m_tray.available() && m_closeAction == "ask") {
        QMetaObject::invokeMethod(m_window, "confirmClose");
    } else {
        quit();
    }
}

void ApplicationLifecycle::quit()
{
    if (flush()) {
        QCoreApplication::quit();
        return;
    }
    show({}, false);
    if (draftsPreserved()) {
        QMetaObject::invokeMethod(m_window, "confirmQuit");
    }
}

void ApplicationLifecycle::quitWithDrafts()
{
    if (draftsPreserved()) {
        QCoreApplication::quit();
    }
}
