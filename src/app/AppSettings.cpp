#include "AppSettings.h"

#include <KConfig>
#include <KConfigGroup>
#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QGuiApplication>
#include <QFont>
#include <QSaveFile>
#include <QStandardPaths>

namespace {
constexpr auto rc = "zettick/zettickrc";

QString configPath()
{
    return QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
}

QString autostartPath()
{
    return configPath() + "/autostart/org.zettick.Zettick.desktop";
}

QString choice(const QString &value, const QStringList &values)
{
    return values.contains(value) ? value : values.constFirst();
}
}

AppSettings::AppSettings(const QString &directory, const KConfigGroup &appearance,
                         const KConfigGroup &general, const KConfigGroup &tray)
    : m_directory(directory)
    , m_noteSize(qBound(0, appearance.readEntry("fontSize", 0), 40))
    , m_interfaceSize(qBound(0, appearance.readEntry("interfaceFontSize", 0), 24))
    , m_monoSize(qBound(0, appearance.readEntry("monoFontSize", 0), 40))
    , m_wrapText(appearance.readEntry("wrapText", true))
    , m_wrapCompanion(appearance.readEntry("wrapCompanion", true))
    , m_trayEnabled(tray.readEntry("enabled", true))
    , m_startupAction(choice(general.readEntry("startupAction", "tray"), {"tray", "restore", "show"}))
    , m_closeAction(choice(general.readEntry("closeAction", "tray"), {"tray", "quit", "ask"}))
    , m_minimizeAction(choice(general.readEntry("minimizeAction", "normal"), {"normal", "tray"}))
    , m_primaryAction(choice(tray.readEntry("primaryAction", "toggle"), {"toggle", "show"}))
{
}

qreal AppSettings::systemFontSize() const
{
    return qMax(8.0, QGuiApplication::font().pointSizeF());
}

QString AppSettings::settingsPath()
{
    return configPath() + "/" + rc;
}

bool AppSettings::managed() const
{
    return QFileInfo(settingsPath()).isSymLink();
}

bool AppSettings::autostartManaged() const
{
    const KConfig config(settingsPath(), KConfig::SimpleConfig);
    return qEnvironmentVariableIsSet("ZETTICK_LOCAL_PROFILE") || QFileInfo(autostartPath()).isSymLink()
        || KConfigGroup(&config, "general").readEntry("autostartManaged", false);
}

bool AppSettings::autostart() const
{
    if (!QFileInfo::exists(autostartPath())) {
        return false;
    }
    const KConfig entry(autostartPath(), KConfig::SimpleConfig);
    return !KConfigGroup(&entry, "Desktop Entry").readEntry("Hidden", false);
}

QString AppSettings::saveAppearance(int noteSize, int interfaceSize, int monoSize, bool wrapText, bool wrapCompanion)
{
    KConfig config(settingsPath(), KConfig::SimpleConfig);
    KConfigGroup appearance(&config, "appearance");
    if (managed() || appearance.isEntryImmutable("fontSize")
        || appearance.isEntryImmutable("interfaceFontSize") || appearance.isEntryImmutable("monoFontSize")
        || appearance.isEntryImmutable("wrapText") || appearance.isEntryImmutable("wrapCompanion")) {
        return tr("Appearance is managed by your configuration.");
    }
    noteSize = qBound(0, noteSize, 40);
    interfaceSize = qBound(0, interfaceSize, 24);
    monoSize = qBound(0, monoSize, 40);
    appearance.writeEntry("fontSize", noteSize);
    appearance.writeEntry("interfaceFontSize", interfaceSize);
    appearance.writeEntry("monoFontSize", monoSize);
    appearance.writeEntry("wrapText", wrapText);
    appearance.writeEntry("wrapCompanion", wrapCompanion);
    if (!config.sync()) {
        return tr("Could not save appearance settings.");
    }
    m_noteSize = noteSize;
    m_interfaceSize = interfaceSize;
    m_monoSize = monoSize;
    m_wrapText = wrapText;
    m_wrapCompanion = wrapCompanion;
    emit appearanceChanged();
    return tr("Appearance saved.");
}

QString AppSettings::saveDirectory(const QString &input)
{
    const auto path = input.trimmed();
    if (!QDir::isAbsolutePath(path)) {
        return tr("Enter an absolute folder path.");
    }
    KConfig config(settingsPath(), KConfig::SimpleConfig);
    KConfigGroup storage(&config, "storage");
    if (managed() || storage.isEntryImmutable("directory")) {
        return tr("The storage location is managed by your configuration.");
    }
    if (QFileInfo::exists(path) && !QFileInfo(path).isDir()) {
        return tr("Choose a folder.");
    }
    const auto cleaned = QDir::cleanPath(path);
    storage.writeEntry("directory", cleaned);
    if (!config.sync()) {
        return tr("Could not save the storage location.");
    }
    m_directory = cleaned;
    emit directoryChanged();
    return tr("Restart Zettick to open the new location. Existing notes stay in their current folder.");
}

QString AppSettings::saveLifecycle(bool enabled, const QString &startup, const QString &close,
                                   const QString &minimize, const QString &primary)
{
    KConfig config(settingsPath(), KConfig::SimpleConfig);
    KConfigGroup general(&config, "general");
    KConfigGroup tray(&config, "tray");
    if (managed() || general.isEntryImmutable("startupAction") || general.isEntryImmutable("closeAction")
        || general.isEntryImmutable("minimizeAction") || tray.isEntryImmutable("enabled")
        || tray.isEntryImmutable("primaryAction")) {
        return tr("Window and tray behavior are managed by your configuration.");
    }
    general.writeEntry("startupAction", enabled ? choice(startup, {"tray", "restore", "show"}) : "show");
    general.writeEntry("closeAction", choice(close, {"tray", "quit", "ask"}));
    general.writeEntry("minimizeAction", choice(minimize, {"normal", "tray"}));
    tray.writeEntry("enabled", enabled);
    tray.writeEntry("primaryAction", choice(primary, {"toggle", "show"}));
    if (!config.sync()) {
        return tr("Could not save tray settings.");
    }
    m_trayEnabled = enabled;
    m_startupAction = general.readEntry("startupAction", "show");
    m_closeAction = general.readEntry("closeAction", "tray");
    m_minimizeAction = general.readEntry("minimizeAction", "normal");
    m_primaryAction = tray.readEntry("primaryAction", "toggle");
    emit lifecycleChanged();
    return tr("Settings saved. Restart Zettick to apply them.");
}

QString AppSettings::setAutostart(bool enabled)
{
    const auto path = autostartPath();
    if (autostartManaged()) {
        return tr("Login startup is managed externally or unavailable in the checkout launcher.");
    }
    const bool exists = QFileInfo::exists(path);
    if (exists) {
        const KConfig entry(path, KConfig::SimpleConfig);
        if (!KConfigGroup(&entry, "Desktop Entry").readEntry("X-Zettick-Managed", false)) {
            return tr("Open Plasma Autostart settings to change the existing entry.");
        }
    }
    if (!enabled) {
        if (exists && !QFile::remove(path)) {
            return tr("Could not remove the login startup entry.");
        }
    } else {
        const auto executable = QCoreApplication::applicationDirPath() + "/zettick";
        if (!QFileInfo(executable).isExecutable() || executable.contains(u'\n')
            || !QDir().mkpath(QFileInfo(path).absolutePath())) {
            return tr("Could not locate the installed application or create the autostart folder.");
        }
        auto escaped = executable;
        escaped.replace("\\", "\\\\\\\\").replace("\"", "\\\\\"").replace("%", "%%")
            .replace("$", "\\\\$").replace("`", "\\\\`");
        QSaveFile file(path);
        const auto data = ("[Desktop Entry]\nType=Application\nName=Zettick\nIcon=org.zettick.Zettick\nExec=\"" + escaped
            + "\" --autostart\nTerminal=false\nX-Zettick-Managed=true\n").toUtf8();
        if (!file.open(QIODevice::WriteOnly) || file.write(data) != data.size() || !file.commit()) {
            return tr("Could not write the login startup entry.");
        }
    }
    emit lifecycleChanged();
    return enabled ? tr("Zettick will start at login.") : tr("Login startup disabled.");
}
