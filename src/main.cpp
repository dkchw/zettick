#include "app/AppSettings.h"
#include "app/ApplicationLifecycle.h"
#include "app/InstanceController.h"
#include "app/TrayController.h"
#include "storage/Note.h"
#include "pdf/PdfTools.h"

#include <KColorScheme>
#include <KConfigGroup>
#include <KSharedConfig>
#include <QApplication>
#include <QCommandLineParser>
#include <QCryptographicHash>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QStandardPaths>
#include <QTextStream>
#include <QLockFile>
#include <QQmlApplicationEngine>
#include <QQuickStyle>
#include <QScreen>
#include <QSessionManager>
#include <QSettings>
#include <QTimer>
#include <QWindow>

int main(int argc, char **argv)
{
    QApplication app(argc, argv);
    app.setApplicationName("zettick");
    app.setApplicationDisplayName("Zettick");
    app.setApplicationVersion("0.2.0");
    app.setDesktopFileName("org.zettick.Zettick");
    app.setWindowIcon(QIcon::fromTheme(app.desktopFileName(), QIcon(":/icons/org.zettick.Zettick.png")));
    app.setQuitOnLastWindowClosed(false);

    QCommandLineParser parser;
    parser.setApplicationDescription("Local Markdown sticky notes");
    parser.addHelpOption();
    parser.addVersionOption();
    parser.addOptions({
        {"background", "Start in the tray where available."},
        {"autostart", "Apply the configured login startup action."},
        {"show", "Show the note."},
        {"hide", "Hide the running note."},
        {"toggle", "Toggle visibility."},
        {"quit", "Request a graceful exit."},
        {"diagnostics", "Report platform, tray and window state without note contents."},
    });
    parser.process(app);
    const auto options = parser.optionNames();
    if (!parser.positionalArguments().isEmpty() || options.size() > 1) {
        parser.showHelp(2);
    }
    const auto command = options.isEmpty() ? QString("show") : options.constFirst();
    const auto token = qEnvironmentVariable("XDG_ACTIVATION_TOKEN");
    const auto configRoot = QStandardPaths::writableLocation(QStandardPaths::GenericConfigLocation);
    InstanceController instance(configRoot + '\n' + qEnvironmentVariable("WAYLAND_DISPLAY"));
    QString response;
    switch (instance.acquire(command, token, response)) {
    case InstanceController::Result::Error:
        qCritical().noquote() << response;
        return 1;
    case InstanceController::Result::Forwarded:
        if (!response.isEmpty()) {
            QTextStream(stdout) << response << Qt::endl;
        }
        return 0;
    case InstanceController::Result::Absent:
        if (command == "diagnostics") {
            QTextStream(stdout) << "platform=" << QGuiApplication::platformName()
                                << "\ninstanceRunning=false" << Qt::endl;
        }
        return 0;
    case InstanceController::Result::Primary:
        break;
    }

    const KConfig config(AppSettings::settingsPath(), KConfig::SimpleConfig);
    const KConfigGroup storage(&config, "storage");
    const KConfigGroup window(&config, "window");
    const KConfigGroup appearance(&config, "appearance");
    const KConfigGroup general(&config, "general");
    const KConfigGroup trayConfig(&config, "tray");
    const auto data = storage.readEntry("directory", QStandardPaths::writableLocation(QStandardPaths::AppLocalDataLocation));
    const auto state = qEnvironmentVariableIsEmpty("XDG_STATE_HOME")
        ? QDir::homePath() + "/.local/state/zettick"
        : qEnvironmentVariable("XDG_STATE_HOME") + "/zettick";
    if (!QDir::isAbsolutePath(data) || !QDir().mkpath(data)) {
        qCritical("Could not create the Zettick data directory.");
        return 1;
    }
    const auto library = QDir(data).canonicalPath();
    QLockFile lock(library + "/.note.lock");
    if (!lock.tryLock()) {
        qCritical("Could not lock the Zettick library.");
        return 1;
    }
    if (QFileInfo(library + "/notes").isSymLink()) {
        qCritical("The notes directory is a symbolic link. The library was left untouched.");
        return 1;
    }

    if (qEnvironmentVariableIsEmpty("QT_QUICK_CONTROLS_STYLE")
        && qEnvironmentVariable("XDG_CURRENT_DESKTOP").contains("KDE", Qt::CaseInsensitive)) {
        QQuickStyle::setStyle("org.kde.desktop");
    }
    // Explicit override for a named KDE color configuration. Normal launch uses the desktop palette.
    const auto colorFile = qEnvironmentVariable("ZETTICK_KDE_COLOR_CONFIG");
    if (QFileInfo(colorFile).isReadable()) {
        const auto colors = KSharedConfig::openConfig(colorFile, KConfig::SimpleConfig);
        if (colors->hasGroup("Colors:View") && colors->hasGroup("Colors:Window")) {
            app.setPalette(KColorScheme::createApplicationPalette(colors));
        }
    }

    const auto libraryId = QString::fromLatin1(QCryptographicHash::hash(
        library.toUtf8(), QCryptographicHash::Sha256).toHex());
    const auto libraryState = state + "/" + libraryId;
    QSettings session(libraryState + "/window.ini", QSettings::IniFormat);
    const auto delay = qBound(0, storage.readEntry("autosaveIntervalMs", 500), 10000);
    QStringList legacyDrafts;
    for (const auto &path : {state + "/note-draft.md", libraryState + "/additional-draft.md"}) {
        if (QFileInfo::exists(path)) {
            legacyDrafts.append(path);
        }
    }
    Note note(library + "/notes/note.md", libraryState + "/checklist-draft.json", delay);
    Note additional(library + "/notes/additional.md", libraryState + "/companion-draft.json", delay);

    AppSettings settings(library, appearance, general, trayConfig);
    TrayController tray(trayConfig.readEntry("enabled", true));
    ApplicationLifecycle lifecycle(note, additional, tray, legacyDrafts.join("\n"),
        general.readEntry("closeAction", "tray"), general.readEntry("minimizeAction", "normal"),
        trayConfig.readEntry("primaryAction", "toggle"));
    QObject::connect(&instance, &InstanceController::commandReceived, &lifecycle, &ApplicationLifecycle::command);

    const auto available = app.primaryScreen() ? app.primaryScreen()->availableSize() : QSize(360, 600);
    const auto storedMode = session.value("mode", 0).toInt();
    const auto mode = storedMode == 2 && session.value("modeSchema", 0).toInt() == 0 ? 0 : qBound(0, storedMode, 2);
    const bool previousVisible = session.value("visible", false).toBool();
    PdfTools pdfTools;
    QQmlApplicationEngine engine;
    engine.setInitialProperties({
        {"note", QVariant::fromValue(&note)}, {"additional", QVariant::fromValue(&additional)},
        {"settings", QVariant::fromValue(&settings)}, {"lifecycle", QVariant::fromValue(&lifecycle)},
        {"pdfTools", QVariant::fromValue(&pdfTools)}, {"mode", mode},
        {"splitRatio", qBound(0.15, session.value("splitRatio", 0.5).toDouble(), 0.85)},
        {"companionRatio", qBound(0.15, session.value("companionRatio", 0.34).toDouble(), 0.85)},
        {"companionVisible", session.value("companionVisible", false).toBool()},
        {"width", qBound(240, session.value("width", window.readEntry("defaultWidth", 360)).toInt(), qMax(240, available.width()))},
        {"height", qBound(180, session.value("height", window.readEntry("defaultHeight", 600)).toInt(), qMax(180, available.height()))},
    });
    engine.load(QUrl("qrc:/qml/NoteWindow.qml"));
    if (engine.rootObjects().isEmpty()) {
        return 1;
    }
    auto *view = qobject_cast<QWindow *>(engine.rootObjects().constFirst());
    lifecycle.attach(view);

    const auto saveWindow = [&] {
        session.setValue("modeSchema", 1);
        for (const auto *key : {"mode", "splitRatio", "companionRatio", "companionVisible"}) {
            session.setValue(key, view->property(key));
        }
        session.setValue("visible", lifecycle.shown());
        if (view->windowState() == Qt::WindowNoState) {
            session.setValue("width", view->width());
            session.setValue("height", view->height());
        }
        session.sync();
    };
    QTimer saveTimer;
    saveTimer.setSingleShot(true);
    saveTimer.setInterval(350);
    QObject::connect(view, &QWindow::widthChanged, &saveTimer, qOverload<>(&QTimer::start));
    QObject::connect(view, &QWindow::heightChanged, &saveTimer, qOverload<>(&QTimer::start));
    QObject::connect(view, &QWindow::visibleChanged, &saveTimer, qOverload<>(&QTimer::start));
    QObject::connect(view, SIGNAL(modeChanged()), &saveTimer, SLOT(start()));
    QObject::connect(view, SIGNAL(splitRatioChanged()), &saveTimer, SLOT(start()));
    QObject::connect(view, SIGNAL(companionRatioChanged()), &saveTimer, SLOT(start()));
    QObject::connect(view, SIGNAL(companionVisibleChanged()), &saveTimer, SLOT(start()));
    QObject::connect(&saveTimer, &QTimer::timeout, &app, saveWindow);
    QObject::connect(&app, &QCoreApplication::aboutToQuit, &app, saveWindow);
    QObject::connect(&app, &QGuiApplication::commitDataRequest, &app, [&](QSessionManager &manager) {
        manager.setRestartHint(QSessionManager::RestartNever);
        lifecycle.flush();
        saveWindow();
    });

    QObject::connect(&app, &QGuiApplication::saveStateRequest, &app, [](QSessionManager &manager) {
        manager.setRestartHint(QSessionManager::RestartNever);
    });

    lifecycle.startup(command, general.readEntry("startupAction", "tray"), previousVisible, token);
    return app.exec();
}
