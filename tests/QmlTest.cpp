#include "storage/Note.h"
#include "pdf/PdfTools.h"
#include <QClipboard>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QGuiApplication>
#include <QMimeData>

#include <QQmlContext>
#include <QQmlEngine>
#include <QQuickWindow>
#include <QTemporaryDir>
#include <QtQuickTest/quicktest.h>
#include <QCoreApplication>
#include <QtTest/QTest>
#include <QQuickItem>
#include <memory>

class QuickTestSetup : public QObject
{
    Q_OBJECT

public:
    Q_INVOKABLE bool dropPdf(QQuickWindow *window, const QUrl &url) const
    {
        QMimeData mime;
        mime.setUrls({url});
        const QPoint point(window->width() / 2, window->height() / 2);
        QDragEnterEvent enter(point, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(window, &enter);
        QDropEvent drop(point, Qt::CopyAction, &mime, Qt::LeftButton, Qt::NoModifier);
        QCoreApplication::sendEvent(window, &drop);
        return drop.isAccepted();
    }

    Q_INVOKABLE bool isolatedClipboard() const { return QGuiApplication::platformName() == "offscreen"; }
    Q_INVOKABLE QString clipboardText() const { return QGuiApplication::clipboard()->text(); }

    Q_INVOKABLE bool pressSpace(QQuickItem *target) const
    {
        if (!target->hasActiveFocus()) {
            return false;
        }
        QTest::keyClick(target->window(), Qt::Key_Space);
        return true;
    }

    Q_INVOKABLE bool capture(QQuickWindow *window, const QString &name, int expectedWidth = 0) const
    {
        const auto directory = qEnvironmentVariable("ZETTICK_TEST_SCREENSHOTS");
        if (directory.isEmpty()) {
            return true;
        }
        // A Wayland configure and KDE transitions can outlive the QML width change.
        // Wait only when explicitly collecting screenshots.
        if (!QTest::qWaitForWindowExposed(window)) {
            return false;
        }
        QTest::qWait(350);
        if (expectedWidth && window->width() != expectedWidth) {
            return false;
        }
        const auto image = window->grabWindow();
        qInfo().nospace() << name << " " << window->width() << "x" << window->height()
                          << " logical, DPR " << window->devicePixelRatio() << ", pixels " << image.size();
        return image.save(directory + "/" + name + ".png");
    }

public slots:
    void applicationAvailable()
    {
        QCoreApplication::setApplicationVersion(QStringLiteral(ZETTICK_VERSION));
        m_note = std::make_unique<Note>(m_directory.filePath("note.md"), m_directory.filePath("draft.json"), 0,
            m_directory.filePath("history/checklist"));
        m_additional = std::make_unique<Note>(m_directory.filePath("additional.md"), m_directory.filePath("companion-draft.json"), 0,
            m_directory.filePath("history/companion"));
    }

    void qmlEngineAvailable(QQmlEngine *engine)
    {
        engine->rootContext()->setContextProperty("testPdfTools", &m_pdf);
        engine->rootContext()->setContextProperty("testPdfOutput", QUrl::fromLocalFile(m_directory.path()));
        engine->rootContext()->setContextProperty("fixture", m_note.get());
        engine->rootContext()->setContextProperty("fixtureAdditional", m_additional.get());
        engine->rootContext()->setContextProperty("nativeEvidence", this);
    }

private:
    PdfTools m_pdf;
    QTemporaryDir m_directory;
    std::unique_ptr<Note> m_note;
    std::unique_ptr<Note> m_additional;
};

QUICK_TEST_MAIN_WITH_SETUP(zettick, QuickTestSetup)
#include "QmlTest.moc"
