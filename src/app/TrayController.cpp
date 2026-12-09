#include "TrayController.h"

#include <KStatusNotifierItem>
#include <QAction>
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusServiceWatcher>
#include <QDBusVariant>
#include <QMenu>
#include <QGuiApplication>

namespace {
constexpr auto watcher = "org.kde.StatusNotifierWatcher";
constexpr auto path = "/StatusNotifierWatcher";
}

TrayController::TrayController(bool enabled, QObject *parent)
    : QObject(parent)
{
    if (!enabled) {
        return;
    }
    m_item = new KStatusNotifierItem("org.zettick.Zettick", this);
    m_item->setStatus(KStatusNotifierItem::Active);
    m_item->setCategory(KStatusNotifierItem::ApplicationStatus);
    m_item->setTitle("Zettick");
    const auto icon = QGuiApplication::windowIcon();
    m_item->setIconByPixmap(icon);
    m_item->setToolTip(icon, "Zettick", QString());
    m_item->setStandardActionsEnabled(false);

    auto *menu = new QMenu;
    menu->addAction(tr("Open note"), this, &TrayController::openRequested);
    m_toggle = menu->addAction(tr("Show note"), this, &TrayController::toggleRequested);
    menu->addAction(tr("Settings"), this, &TrayController::settingsRequested);
    menu->addSeparator();
    menu->addAction(tr("Quit"), this, &TrayController::quitRequested);
    m_item->setContextMenu(menu);
    connect(m_item, &KStatusNotifierItem::activateRequested, this, &TrayController::primaryAction);

    auto bus = QDBusConnection::sessionBus();
    auto *service = new QDBusServiceWatcher(watcher, bus, QDBusServiceWatcher::WatchForOwnerChange, this);
    connect(service, &QDBusServiceWatcher::serviceOwnerChanged, this, &TrayController::refreshAvailability);
    bus.connect(watcher, path, watcher, "StatusNotifierHostRegistered", this, SLOT(refreshAvailability()));
    bus.connect(watcher, path, watcher, "StatusNotifierHostUnregistered", this, SLOT(refreshAvailability()));
    refreshAvailability();
}

void TrayController::refreshAvailability()
{
    auto query = QDBusMessage::createMethodCall(watcher, path, "org.freedesktop.DBus.Properties", "Get");
    query << watcher << "IsStatusNotifierHostRegistered";
    const auto reply = QDBusConnection::sessionBus().call(query, QDBus::Block, 750);
    const bool available = m_item && reply.type() == QDBusMessage::ReplyMessage
        && !reply.arguments().isEmpty() && qvariant_cast<QDBusVariant>(reply.arguments().constFirst()).variant().toBool();
    if (m_available != available) {
        m_available = available;
        emit availabilityChanged();
    }
}

void TrayController::setWindowShown(bool shown)
{
    if (m_toggle) {
        m_toggle->setText(shown ? tr("Hide note") : tr("Show note"));
    }
}

QString TrayController::activationToken() const
{
    return m_item ? m_item->providedToken() : QString();
}
