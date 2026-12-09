#include "pdf/PdfTools.h"

#include <QDir>
#include <QFile>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtTest>
#include <algorithm>

namespace {
QList<int> pageIds(const QString &pdf)
{
    QProcess process;
    process.start(QStringLiteral(ZETTICK_QPDF), {"--json", "--json-key=pages", "--json-key=qpdf", pdf});
    if (!process.waitForFinished() || process.exitCode() != 0)
        return {};
    const auto data = QJsonDocument::fromJson(process.readAllStandardOutput()).object();
    const auto objects = data["qpdf"].toArray().last().toObject();
    QList<int> ids;
    for (const auto &page : data["pages"].toArray()) {
        const auto ref = page.toObject()["object"].toString();
        ids.append(objects["obj:" + ref].toObject()["value"].toObject()["/TestPage"].toInt());
    }
    return ids;
}
}

class PdfTest : public QObject {
    Q_OBJECT
private slots:
    void outlineAndValidation()
    {
        PdfTools tools;
        tools.load(QUrl::fromLocalFile(PDF_FIXTURE));
        QTRY_VERIFY(!tools.busy());
        QCOMPARE(tools.pages(), 8);
        QCOMPARE(tools.desktop().toLocalFile(), QStandardPaths::writableLocation(QStandardPaths::DesktopLocation));
        QCOMPARE(tools.markdown(false), "- Field notes\n    - Survey \\[A\\]\n- Reference");
        QCOMPARE(tools.markdown(true), "- Field notes (p. 2)\n    - Survey \\[A\\] (p. 3)\n- Reference (p. 5)");
        for (const auto &bad : {"0", "8", "2,", "2, nine", ""})
            QVERIFY(!tools.plan(PdfTools::LastPage, bad, false)["error"].toString().isEmpty());
        QVERIFY(!tools.plan(PdfTools::FirstPage, "1", true)["error"].toString().isEmpty());
        QCOMPARE(tools.plan(PdfTools::FirstPage, "8, 2, 8", false)["ranges"].toList().size(), 3);
        tools.load(QUrl("https://example.invalid/remote.pdf"));
        QCOMPARE(tools.pages(), 0);
        QVERIFY(!tools.message().isEmpty());
    }

    void multipleSectionsAndLevels_data()
    {
        QTest::addColumn<int>("method");
        QTest::addColumn<bool>("individual");
        QTest::addColumn<int>("level");
        QTest::addColumn<QList<int>>("selection");
        QTest::addColumn<QList<QList<int>>>("expected");
        QTest::newRow("chapter-level") << int(PdfTools::Bookmark) << false << 1 << QList<int>{}
            << QList<QList<int>>{{1},{2,3,4,5,6},{7,8}};
        QTest::newRow("section-level") << int(PdfTools::Bookmark) << false << 2 << QList<int>{}
            << QList<QList<int>>{{1},{2,3,4},{5,6},{7,8}};
        QTest::newRow("all-levels") << int(PdfTools::Bookmark) << false << 0 << QList<int>{}
            << QList<QList<int>>{{1},{2},{3,4},{5,6},{7,8}};
        // Two aliases yield identical page ranges and sanitized filenames.
        QTest::newRow("parent-and-both-aliases") << int(PdfTools::Bookmark) << true << 0 << QList<int>{4,1,2,3,4}
            << QList<QList<int>>{{2,3,4,5,6},{2,3,4},{3,4},{3,4}};
        QTest::newRow("last-page-selection") << int(PdfTools::LastPage) << true << 0 << QList<int>{2,0}
            << QList<QList<int>>{{1,2,3},{6,7,8}};
        QTest::newRow("first-page-selection") << int(PdfTools::FirstPage) << true << 0 << QList<int>{2,0}
            << QList<QList<int>>{{1,2},{5,6,7,8}};
    }

    void multipleSectionsAndLevels()
    {
        QFETCH(int, method);
        QFETCH(bool, individual);
        QFETCH(int, level);
        QFETCH(QList<int>, selection);
        QFETCH(QList<QList<int>>, expected);
        PdfTools tools;
        tools.load(QUrl::fromLocalFile(QFileInfo(PDF_FIXTURE).dir().filePath("chapters.pdf")));
        QTRY_VERIFY(!tools.busy());
        QCOMPARE(tools.pages(), 8);
        QCOMPARE(tools.bookmarkLevels().size(), 3);
        const auto preview = tools.plan(method, "3,5", individual, level);
        QVERIFY(preview["error"].toString().isEmpty());
        QList<QList<int>> previewPages;
        const auto rows = preview["ranges"].toList();
        for (int i = 0; i < rows.size(); ++i) {
            if (individual && !selection.contains(i))
                continue;
            const auto row = rows[i].toMap();
            QList<int> pages;
            for (int p = row["first"].toInt(); p <= row["last"].toInt(); ++p)
                pages.append(p);
            previewPages.append(pages);
        }
        QCOMPARE(previewPages, expected);
        if (!individual && level == 1)
            QCOMPARE(rows[1].toMap()["title"].toString(), "Chapter 1");

        QTemporaryDir out;
        tools.exportPdf(QUrl::fromLocalFile(out.path()), method, "3,5", individual, selection, level);
        QTRY_VERIFY(!tools.busy());
        QVERIFY2(tools.message().startsWith("Saved to "), qPrintable(tools.message()));
        const QDir batch(tools.message().mid(9));
        const auto files = batch.entryList({"*.pdf"}, QDir::Files, QDir::Name);
        QCOMPARE(files.size(), expected.size());
        QList<QList<int>> written;
        for (const auto &file : files)
            written.append(pageIds(batch.filePath(file)));
        if (individual) {
            // A child and parent may share a starting page and sort differently by filename.
            std::sort(expected.begin(), expected.end());
            std::sort(written.begin(), written.end());
        }
        QCOMPARE(written, expected);
    }

    void invalidSelectionsWriteNothing()
    {
        PdfTools tools;
        tools.load(QUrl::fromLocalFile(PDF_FIXTURE));
        QTRY_VERIFY(!tools.busy());
        QTemporaryDir out;
        for (const auto &selection : QList<QList<int>>{{}, {1, 99}, {-1, 0}}) {
            tools.exportPdf(QUrl::fromLocalFile(out.path()), PdfTools::Bookmark, "", true, selection);
            QVERIFY(!tools.busy());
            QVERIFY(tools.message().contains("Select one or more"));
        }
        tools.exportPdf(QUrl::fromLocalFile(out.path()), PdfTools::Bookmark, "", false, {}, 9);
        QVERIFY(!tools.busy());
        QVERIFY(tools.message().contains("bookmark level"));
        QVERIFY(QDir(out.path()).isEmpty());
    }

    void split_data()
    {
        QTest::addColumn<bool>("individual");
        QTest::addColumn<int>("method");
        QTest::addColumn<QList<QList<int>>>("expected");
        for (bool individual : {true, false}) {
            const QByteArray prefix = individual ? "individual-" : "entire-";
            QTest::newRow(prefix + "last") << individual << int(PdfTools::LastPage)
                << (individual ? QList<QList<int>>{{4,5}} : QList<QList<int>>{{1,2,3},{4,5},{6,7,8}});
            QTest::newRow(prefix + "first") << individual << int(PdfTools::FirstPage)
                << (individual ? QList<QList<int>>{{3,4}} : QList<QList<int>>{{1,2},{3,4},{5,6,7,8}});
            QTest::newRow(prefix + "bookmark") << individual << int(PdfTools::Bookmark)
                << (individual ? QList<QList<int>>{{2,3,4}} : QList<QList<int>>{{1},{2},{3,4},{5,6,7,8}});
        }
    }

    void split()
    {
        QFETCH(bool, individual);
        QFETCH(int, method);
        QFETCH(QList<QList<int>>, expected);
        QTemporaryDir dir;
        const auto source = dir.filePath("source.pdf");
        QVERIFY(QFile::copy(PDF_FIXTURE, source));
        PdfTools tools;
        tools.load(QUrl::fromLocalFile(source));
        QTRY_VERIFY(!tools.busy());
        QCOMPARE(tools.pages(), 8);
        QFile replacement(source);
        QVERIFY(replacement.open(QIODevice::WriteOnly | QIODevice::Truncate));
        replacement.write("changed on disk");
        replacement.close();

        const auto out = dir.filePath("exports");
        for (int repeat = 1; repeat <= 2; ++repeat) {
            tools.exportPdf(QUrl::fromLocalFile(out), method, "5,3,5", individual, {1});
            QTRY_VERIFY(!tools.busy());
            QVERIFY2(tools.message().startsWith("Saved to "), qPrintable(tools.message()));
            const auto path = tools.message().mid(9);
            if (repeat == 2)
                QVERIFY(path.contains(" (2)"));
            const QStringList files = individual ? QStringList{QFileInfo(path).fileName()}
                : QDir(path).entryList({"*.pdf"}, QDir::Files, QDir::Name);
            QCOMPARE(files.size(), expected.size());
            for (int i = 0; i < files.size(); ++i)
                QCOMPARE(pageIds(individual ? path : QDir(path).filePath(files[i])), expected[i]);
            if (repeat == 2) {
                PdfTools unbookmarked;
                unbookmarked.load(QUrl::fromLocalFile(individual ? path : QDir(path).filePath(files.last())));
                QTRY_VERIFY(!unbookmarked.busy());
                QVERIFY(unbookmarked.pages() >= 2);
                QVERIFY(unbookmarked.markdown(true).isEmpty());
                QVERIFY(!unbookmarked.plan(PdfTools::Bookmark, "", true)["error"].toString().isEmpty());
                QCOMPARE(unbookmarked.plan(PdfTools::LastPage, "1", false)["ranges"].toList().size(), 2);
            }
        }
        tools.load(QUrl::fromLocalFile(source));
        QTRY_VERIFY(!tools.busy());
        QCOMPARE(tools.pages(), 0);
        QVERIFY(!tools.message().isEmpty());
        QVERIFY(replacement.open(QIODevice::ReadOnly));
        QCOMPARE(replacement.readAll(), "changed on disk");
    }
};

QTEST_GUILESS_MAIN(PdfTest)
#include "PdfTest.moc"
