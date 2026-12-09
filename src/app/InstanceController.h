#pragma once

#include <QDBusConnection>
#include <QObject>

class InstanceController : public QObject
{
    Q_OBJECT
    Q_CLASSINFO("D-Bus Interface", "local.InstanceController")

public:
    explicit InstanceController(const QString &profile);
    enum class Result { Primary, Forwarded, Absent, Error };
    Result acquire(const QString &command, const QString &activationToken, QString &response);

public slots:
    Q_SCRIPTABLE QString dispatch(const QString &command, const QString &activationToken);

signals:
    void commandReceived(const QString &command, const QString &activationToken, QString &response);

private:
    QDBusConnection m_bus = QDBusConnection::sessionBus();
    QString m_service;
};
