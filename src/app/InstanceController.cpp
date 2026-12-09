#include "InstanceController.h"

#include <QCryptographicHash>
#include <QDBusMessage>
#include <QDBusConnectionInterface>
#include <QDBusReply>

namespace {
constexpr auto objectPath = "/org/zettick/Zettick";
}

InstanceController::InstanceController(const QString &profile)
    : m_service("org.zettick.Zettick.p" + QString::fromLatin1(QCryptographicHash::hash(
        profile.toUtf8(), QCryptographicHash::Sha256).toHex()))
{
}

InstanceController::Result InstanceController::acquire(const QString &command, const QString &token,
                                                       QString &response)
{
    if (!m_bus.isConnected()) {
        response = tr("Could not connect to the desktop session bus.");
        return Result::Error;
    }

    if (command == "diagnostics" || command == "quit" || command == "hide") {
        const QDBusReply<bool> registered = m_bus.interface()->isServiceRegistered(m_service);
        if (!registered.isValid() || !registered.value()) {
            return Result::Absent;
        }
    } else {
        if (!m_bus.registerObject(objectPath, this, QDBusConnection::ExportScriptableSlots)) {
            response = tr("Could not register the instance endpoint.");
            return Result::Error;
        }
        if (m_bus.registerService(m_service)) {
            return Result::Primary;
        }
    }
    auto message = QDBusMessage::createMethodCall(m_service, objectPath, "local.InstanceController", "dispatch");
    message << command << token;
    const auto reply = m_bus.call(message, QDBus::Block, 10000);
    if (reply.type() != QDBusMessage::ReplyMessage || reply.arguments().isEmpty()) {
        response = tr("Could not contact the running Zettick instance.");
        return Result::Error;
    }
    response = reply.arguments().constFirst().toString();
    return Result::Forwarded;
}

QString InstanceController::dispatch(const QString &command, const QString &token)
{
    QString response;
    if (command == "background" || command == "autostart") {
        return response;
    }
    emit commandReceived(command, token, response);
    return response;
}
