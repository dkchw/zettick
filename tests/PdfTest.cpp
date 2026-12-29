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
constexpr int kAsyncTimeoutMs = 60000;

QList<int> pageIds(const QString &pdf)
{
    QProcess process;
    process.start(QStringLiteral(ZETTICK_QPDF), {"--json", "--json-key=pages", "--json-key=qpdf", pdf});
    if (!process.waitForFinished(kAsyncTimeoutMs) || process.exitCode() != 0)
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

bool checkPdf(const QString &pdf)
{
    QProcess process;
    process.start(QStringLiteral(ZETTICK_QPDF), {"--check", pdf});
    return process.waitForFinished(kAsyncTimeoutMs) && process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
}

QJsonObject pdfJson(const QString &pdf, const QStringList &extraArgs)
{
    QProcess process;
    QStringList args{"--json"};
    args += extraArgs;
    args.append(pdf);
    process.start(QStringLiteral(ZETTICK_QPDF), args);
    if (!process.waitForFinished(kAsyncTimeoutMs) || process.exitCode() != 0)
        return {};
    return QJsonDocument::fromJson(process.readAllStandardOutput()).object();
}

QString outlineMarkdown(const QString &pdf)
{
    PdfTools tools;
    tools.load(QUrl::fromLocalFile(pdf));
    if (!QTest::qWaitFor([&] { return !tools.busy(); }, kAsyncTimeoutMs))
        return QStringLiteral("<timeout>");
    return tools.markdown(true);
}
}

class PdfTest : public QObject {
    Q_OBJECT
private slots:
    void outlineAndValidation()
    {
        PdfTools tools;
        tools.load(QUrl::fromLocalFile(PDF_FIXTURE));
        QTRY_VERIFY_WITH_TIMEOUT(!tools.busy(), kAsyncTimeoutMs);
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
        QTest::addColumn<QStringList>("expectedOutlines");
        QTest::newRow("chapter-level") << int(PdfTools::Bookmark) << false << 1 << QList<int>{}
            << QList<QList<int>>{{1},{2,3,4,5,6},{7,8}}
            << QStringList{
                "",
                "- Chapter 1\n    - Methods (p. 1)\n        - Detail/A (p. 2)\n        - Detail:A (p. 2)\n    - Results (p. 4)",
                "- Chapter 2 (p. 1)",
            };
        QTest::newRow("section-level") << int(PdfTools::Bookmark) << false << 2 << QList<int>{}
            << QList<QList<int>>{{1},{2,3,4},{5,6},{7,8}}
            << QStringList{
                "",
                "- Chapter 1\n    - Methods (p. 1)\n        - Detail/A (p. 2)\n        - Detail:A (p. 2)",
                "- Results (p. 1)",
                "- Chapter 2 (p. 1)",
            };
        QTest::newRow("all-levels") << int(PdfTools::Bookmark) << false << 0 << QList<int>{}
            << QList<QList<int>>{{1},{2},{3,4},{5,6},{7,8}}
            << QStringList{
                "",
                "- Chapter 1\n    - Methods (p. 1)",
                "- Detail/A (p. 1)\n- Detail:A (p. 1)",
                "- Results (p. 1)",
                "- Chapter 2 (p. 1)",
            };
        // Two aliases yield identical page ranges and sanitized filenames.
        QTest::newRow("parent-and-both-aliases") << int(PdfTools::Bookmark) << true << 0 << QList<int>{4,1,2,3,4}
            << QList<QList<int>>{{2,3,4,5,6},{2,3,4},{3,4},{3,4}}
            << QStringList{
                "- Chapter 1\n    - Methods (p. 1)\n        - Detail/A (p. 2)\n        - Detail:A (p. 2)\n    - Results (p. 4)",
                "- Chapter 1\n    - Methods (p. 1)\n        - Detail/A (p. 2)\n        - Detail:A (p. 2)",
                "- Detail/A (p. 1)\n- Detail:A (p. 1)",
                "- Detail/A (p. 1)\n- Detail:A (p. 1)",
            };
        QTest::newRow("last-page-selection") << int(PdfTools::LastPage) << true << 0 << QList<int>{2,0}
            << QList<QList<int>>{{1,2,3},{6,7,8}}
            << QStringList{
                "- Chapter 1\n    - Methods (p. 2)\n        - Detail/A (p. 3)\n        - Detail:A (p. 3)",
                "- Chapter 2 (p. 2)",
            };
        QTest::newRow("first-page-selection") << int(PdfTools::FirstPage) << true << 0 << QList<int>{2,0}
            << QList<QList<int>>{{1,2},{5,6,7,8}}
            << QStringList{
                "- Chapter 1\n    - Methods (p. 2)",
                "- Results (p. 1)\n- Chapter 2 (p. 3)",
            };
    }

    void multipleSectionsAndLevels()
    {
        QFETCH(int, method);
        QFETCH(bool, individual);
        QFETCH(int, level);
        QFETCH(QList<int>, selection);
        QFETCH(QList<QList<int>>, expected);
        QFETCH(QStringList, expectedOutlines);
        PdfTools tools;
        tools.load(QUrl::fromLocalFile(QFileInfo(PDF_FIXTURE).dir().filePath("chapters.pdf")));
        QTRY_VERIFY_WITH_TIMEOUT(!tools.busy(), kAsyncTimeoutMs);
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
        QTRY_VERIFY_WITH_TIMEOUT(!tools.busy(), kAsyncTimeoutMs);
        QVERIFY2(tools.message().startsWith("Saved to "), qPrintable(tools.message()));
        const QDir batch(tools.message().mid(9));
        const auto files = batch.entryList({"*.pdf"}, QDir::Files, QDir::Name);
        QCOMPARE(files.size(), expected.size());
        QCOMPARE(batch.entryList(QDir::Files | QDir::Hidden).size(), files.size());
        QList<QPair<QList<int>, QString>> expectedPairs;
        QList<QPair<QList<int>, QString>> writtenPairs;
        for (int i = 0; i < expected.size(); ++i)
            expectedPairs.append({expected[i], expectedOutlines[i]});
        for (const auto &file : files) {
            const auto filePath = batch.filePath(file);
            QVERIFY2(checkPdf(filePath), qPrintable(filePath));
            writtenPairs.append({pageIds(filePath), outlineMarkdown(filePath)});
        }
        if (individual) {
            // A child and parent may share a starting page and sort differently by filename.
            std::sort(expectedPairs.begin(), expectedPairs.end());
            std::sort(writtenPairs.begin(), writtenPairs.end());
        }
        QCOMPARE(writtenPairs, expectedPairs);
    }

    void invalidSelectionsWriteNothing()
    {
        PdfTools tools;
        tools.load(QUrl::fromLocalFile(PDF_FIXTURE));
        QTRY_VERIFY_WITH_TIMEOUT(!tools.busy(), kAsyncTimeoutMs);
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
        QTest::addColumn<QStringList>("expectedOutlines");
        QTest::newRow("individual-last") << true << int(PdfTools::LastPage)
            << QList<QList<int>>{{4,5}} << QStringList{"- Reference (p. 2)"};
        QTest::newRow("entire-last") << false << int(PdfTools::LastPage)
            << QList<QList<int>>{{1,2,3},{4,5},{6,7,8}}
            << QStringList{"- Field notes (p. 2)\n    - Survey \\[A\\] (p. 3)", "- Reference (p. 2)", ""};
        QTest::newRow("individual-first") << true << int(PdfTools::FirstPage)
            << QList<QList<int>>{{3,4}} << QStringList{"- Survey \\[A\\] (p. 1)"};
        QTest::newRow("entire-first") << false << int(PdfTools::FirstPage)
            << QList<QList<int>>{{1,2},{3,4},{5,6,7,8}}
            << QStringList{"- Field notes (p. 2)", "- Survey \\[A\\] (p. 1)", "- Reference (p. 1)"};
        QTest::newRow("individual-bookmark") << true << int(PdfTools::Bookmark)
            << QList<QList<int>>{{2,3,4}}
            << QStringList{"- Field notes (p. 1)\n    - Survey \\[A\\] (p. 2)"};
        QTest::newRow("entire-bookmark") << false << int(PdfTools::Bookmark)
            << QList<QList<int>>{{1},{2},{3,4},{5,6,7,8}}
            << QStringList{"", "- Field notes (p. 1)", "- Survey \\[A\\] (p. 1)", "- Reference (p. 1)"};
    }

    void split()
    {
        QFETCH(bool, individual);
        QFETCH(int, method);
        QFETCH(QList<QList<int>>, expected);
        QFETCH(QStringList, expectedOutlines);
        QTemporaryDir dir;
        const auto source = dir.filePath("source.pdf");
        QVERIFY(QFile::copy(PDF_FIXTURE, source));
        PdfTools tools;
        tools.load(QUrl::fromLocalFile(source));
        QTRY_VERIFY_WITH_TIMEOUT(!tools.busy(), kAsyncTimeoutMs);
        QCOMPARE(tools.pages(), 8);
        QFile replacement(source);
        QVERIFY(replacement.open(QIODevice::WriteOnly | QIODevice::Truncate));
        replacement.write("changed on disk");
        replacement.close();

        const auto out = dir.filePath("exports");
        for (int repeat = 1; repeat <= 2; ++repeat) {
            tools.exportPdf(QUrl::fromLocalFile(out), method, "5,3,5", individual, {1});
            QTRY_VERIFY_WITH_TIMEOUT(!tools.busy(), kAsyncTimeoutMs);
            QVERIFY2(tools.message().startsWith("Saved to "), qPrintable(tools.message()));
            const auto path = tools.message().mid(9);
            if (repeat == 2)
                QVERIFY(path.contains(" (2)"));
            const QStringList files = individual ? QStringList{QFileInfo(path).fileName()}
                : QDir(path).entryList({"*.pdf"}, QDir::Files, QDir::Name);
            QCOMPARE(files.size(), expected.size());
            for (int i = 0; i < files.size(); ++i) {
                const auto filePath = individual ? path : QDir(path).filePath(files[i]);
                QVERIFY2(checkPdf(filePath), qPrintable(filePath));
                QCOMPARE(pageIds(filePath), expected[i]);
                QCOMPARE(outlineMarkdown(filePath), expectedOutlines[i]);
                if (expectedOutlines[i].isEmpty()) {
                    const auto catalog = pdfJson(filePath, {"--json-key=qpdf", "--json-object=1 0 R"});
                    QVERIFY(!catalog["qpdf"].toArray().last().toObject()["obj:1 0 R"]
                        .toObject()["value"].toObject().contains("/Outlines"));
                }
            }
            if (repeat == 2 && !individual && method == int(PdfTools::LastPage)) {
                // Pages 6-8 of field-guide.pdf have no bookmarks, exercising manual splitting of unbookmarked PDFs.
                PdfTools unbookmarked;
                unbookmarked.load(QUrl::fromLocalFile(QDir(path).filePath(files.last())));
                QTRY_VERIFY_WITH_TIMEOUT(!unbookmarked.busy(), kAsyncTimeoutMs);
                QCOMPARE(unbookmarked.pages(), 3);
                QVERIFY(unbookmarked.markdown(true).isEmpty());
                QVERIFY(!unbookmarked.plan(PdfTools::Bookmark, "", true)["error"].toString().isEmpty());
                QCOMPARE(unbookmarked.plan(PdfTools::LastPage, "1", false)["ranges"].toList().size(), 2);
            }
        }
        tools.load(QUrl::fromLocalFile(source));
        QTRY_VERIFY_WITH_TIMEOUT(!tools.busy(), kAsyncTimeoutMs);
        QCOMPARE(tools.pages(), 0);
        QVERIFY(!tools.message().isEmpty());
        QVERIFY(replacement.open(QIODevice::ReadOnly));
        QCOMPARE(replacement.readAll(), "changed on disk");
    }

    void preservesOutlineMetadataAndEdgeCases()
    {
        QTemporaryDir dir;
        const auto base = pdfJson(PDF_FIXTURE, {"--json-key=pages", "--json-key=qpdf", "--json-object=trailer"});
        const auto pages = base["pages"].toArray();
        QCOMPARE(pages.size(), 8);
        const auto qpdfArray = base["qpdf"].toArray();
        const qint64 maxId = qpdfArray.at(0).toObject()["maxobjectid"].toInteger();
        const auto rootRef = qpdfArray.at(1).toObject()["trailer"].toObject()["value"].toObject()["/Root"].toString();
        const auto rootInfo = pdfJson(PDF_FIXTURE, {"--json-key=qpdf", "--json-object=" + rootRef});
        auto rootDict = rootInfo["qpdf"].toArray().at(1).toObject()["obj:" + rootRef].toObject()["value"].toObject();
        const auto pageRef = [&](int page1) { return pages.at(page1 - 1).toObject()["object"].toString(); };

        // Construct a bookmark tree with a closed node, custom viewports, special titles,
        // an empty title, an unlinked group starting before the split range, and an out-of-range parent.
        const qint64 o = maxId + 1;
        auto ref = [&](qint64 id) { return QStringLiteral("%1 0 R").arg(id); };
        rootDict.insert("/Outlines", ref(o));
        QJsonObject objects{
            {"obj:" + rootRef, QJsonObject{{"value", rootDict}}},
            {"obj:" + ref(o), QJsonObject{{"value", QJsonObject{
                {"/Type", "/Outlines"}, {"/First", ref(o + 1)}, {"/Last", ref(o + 7)}, {"/Count", 3},
            }}}},
            // Closed parent (p. 3) with two children (p. 4 in range, p. 7 out of range).
            {"obj:" + ref(o + 1), QJsonObject{{"value", QJsonObject{
                {"/Title", QString::fromUtf8("u:u:Café — 日本語 🚀 \"A\"")},
                {"/Parent", ref(o)}, {"/Next", ref(o + 4)},
                {"/First", ref(o + 2)}, {"/Last", ref(o + 3)}, {"/Count", -2},
                {"/Dest", QJsonArray{pageRef(3), "/XYZ", QJsonValue::Null, 400, QJsonValue::Null}},
            }}}},
            {"obj:" + ref(o + 2), QJsonObject{{"value", QJsonObject{
                {"/Title", "u:b:1234"}, {"/Parent", ref(o + 1)}, {"/Next", ref(o + 3)},
                {"/Dest", QJsonArray{pageRef(4), "/FitR", 10, 20, 290, 380}},
            }}}},
            {"obj:" + ref(o + 3), QJsonObject{{"value", QJsonObject{
                {"/Title", "u:Outside child"}, {"/Parent", ref(o + 1)}, {"/Prev", ref(o + 2)},
                {"/Dest", QJsonArray{pageRef(7), "/Fit"}},
            }}}},
            // Unlinked grouping heading whose earliest child (p. 1) is outside [3, 5].
            {"obj:" + ref(o + 4), QJsonObject{{"value", QJsonObject{
                {"/Title", "u:Dropped group"}, {"/Parent", ref(o)}, {"/Prev", ref(o + 1)}, {"/Next", ref(o + 7)},
                {"/First", ref(o + 5)}, {"/Last", ref(o + 6)}, {"/Count", 2},
            }}}},
            {"obj:" + ref(o + 5), QJsonObject{{"value", QJsonObject{
                {"/Title", "u:Earlier"}, {"/Parent", ref(o + 4)}, {"/Next", ref(o + 6)},
                {"/Dest", QJsonArray{pageRef(1), "/Fit"}},
            }}}},
            {"obj:" + ref(o + 6), QJsonObject{{"value", QJsonObject{
                {"/Title", "u:"}, {"/Parent", ref(o + 4)}, {"/Prev", ref(o + 5)},
                {"/Dest", QJsonArray{pageRef(5), "/FitH", 500}},
            }}}},
            // Unlinked grouping heading whose earliest child (p. 4) is inside [3, 5].
            {"obj:" + ref(o + 7), QJsonObject{{"value", QJsonObject{
                {"/Title", "u:Kept group"}, {"/Parent", ref(o)}, {"/Prev", ref(o + 4)},
                {"/First", ref(o + 8)}, {"/Last", ref(o + 8)}, {"/Count", 1},
            }}}},
            {"obj:" + ref(o + 8), QJsonObject{{"value", QJsonObject{
                {"/Title", "u:Inside"}, {"/Parent", ref(o + 7)},
                {"/Dest", QJsonArray{pageRef(4), "/Fit"}},
            }}}},
        };

        const auto jsonPath = dir.filePath("source-outlines.json");
        QFile jsonFile(jsonPath);
        QVERIFY(jsonFile.open(QIODevice::WriteOnly));
        jsonFile.write(QJsonDocument(QJsonObject{{"qpdf", QJsonArray{
            QJsonObject{{"jsonversion", 2}}, objects
        }}}).toJson(QJsonDocument::Compact));
        jsonFile.close();

        const auto richSource = dir.filePath("rich.pdf");
        QProcess build;
        build.start(QStringLiteral(ZETTICK_QPDF), {PDF_FIXTURE, "--update-from-json=" + jsonPath, richSource});
        QVERIFY(build.waitForFinished(kAsyncTimeoutMs) && build.exitCode() == 0);
        QVERIFY(checkPdf(richSource));

        PdfTools tools;
        tools.load(QUrl::fromLocalFile(richSource));
        QTRY_VERIFY_WITH_TIMEOUT(!tools.busy(), kAsyncTimeoutMs);
        const auto out = dir.filePath("exports");
        // Split [1,2], [3,5], [6,8] and inspect the middle range [3,5] (index 1).
        tools.exportPdf(QUrl::fromLocalFile(out), PdfTools::FirstPage, "3,6", true, {1});
        QTRY_VERIFY_WITH_TIMEOUT(!tools.busy(), kAsyncTimeoutMs);
        QVERIFY2(tools.message().startsWith("Saved to "), qPrintable(tools.message()));
        const auto exported = tools.message().mid(9);
        QVERIFY2(checkPdf(exported), qPrintable(exported));
        QCOMPARE(pageIds(exported), (QList<int>{3, 4, 5}));

        const auto exportedInfo = pdfJson(exported, {"--json-key=pages", "--json-key=outlines"});
        const auto outPages = exportedInfo["pages"].toArray();
        QCOMPARE(outPages.size(), 3);
        const auto outPageRef = [&](int page1) { return outPages.at(page1 - 1).toObject()["object"].toString(); };
        const auto outlines = exportedInfo["outlines"].toArray();
        QCOMPARE(outlines.size(), 3);

        const auto first = outlines.at(0).toObject();
        QCOMPARE(first["title"].toString(), QString::fromUtf8("u:Café — 日本語 🚀 \"A\""));
        QCOMPARE(first["open"].toBool(), false);
        QCOMPARE(first["destpageposfrom1"].toInt(), 1);
        QCOMPARE(first["dest"].toArray(), (QJsonArray{outPageRef(1), "/XYZ", QJsonValue::Null, 400, QJsonValue::Null}));
        const auto firstKids = first["kids"].toArray();
        QCOMPARE(firstKids.size(), 1);
        const auto fitRChild = firstKids.at(0).toObject();
        QCOMPARE(fitRChild["title"].toString(), QStringLiteral("b:1234"));
        QCOMPARE(fitRChild["destpageposfrom1"].toInt(), 2);
        QCOMPARE(fitRChild["dest"].toArray(), (QJsonArray{outPageRef(2), "/FitR", 10, 20, 290, 380}));

        // "Dropped group" was dropped and its empty-title child on page 5 was promoted to page 3.
        const auto second = outlines.at(1).toObject();
        QCOMPARE(second["title"].toString(), QString());
        QCOMPARE(second["destpageposfrom1"].toInt(), 3);
        QCOMPARE(second["dest"].toArray(), (QJsonArray{outPageRef(3), "/FitH", 500}));

        // "Kept group" starts on page 4 (inside [3,5]), so it stays as an unlinked parent.
        const auto third = outlines.at(2).toObject();
        QCOMPARE(third["title"].toString(), QStringLiteral("Kept group"));
        QVERIFY(third["dest"].isNull());
        const auto thirdKids = third["kids"].toArray();
        QCOMPARE(thirdKids.size(), 1);
        QCOMPARE(thirdKids.at(0).toObject()["title"].toString(), QStringLiteral("Inside"));
        QCOMPARE(thirdKids.at(0).toObject()["destpageposfrom1"].toInt(), 2);
    }

    void clearResetsSourceAndMessage()
    {
        PdfTools tools;
        tools.load(QUrl::fromLocalFile(PDF_FIXTURE));
        QTRY_VERIFY_WITH_TIMEOUT(!tools.busy(), kAsyncTimeoutMs);
        QCOMPARE(tools.pages(), 8);
        QVERIFY(!tools.fileName().isEmpty());
        QVERIFY(!tools.markdown(true).isEmpty());
        QTemporaryDir out;
        tools.exportPdf(QUrl::fromLocalFile(out.path()), PdfTools::Bookmark, "", true, {1});
        QTRY_VERIFY_WITH_TIMEOUT(!tools.busy(), kAsyncTimeoutMs);
        QVERIFY(tools.message().startsWith("Saved to "));

        tools.clear();
        QCOMPARE(tools.pages(), 0);
        QVERIFY(tools.fileName().isEmpty());
        QVERIFY(tools.message().isEmpty());
        QVERIFY(tools.markdown(true).isEmpty());
        QCOMPARE(tools.bookmarkLevels().size(), 1);
        QVERIFY(tools.plan(PdfTools::Bookmark, "", true)["ranges"].toList().isEmpty());
        QVERIFY(tools.plan(PdfTools::Bookmark, "", true)["error"].toString().isEmpty());

        tools.load(QUrl::fromLocalFile(QFileInfo(PDF_FIXTURE).dir().filePath("chapters.pdf")));
        QTRY_VERIFY_WITH_TIMEOUT(!tools.busy(), kAsyncTimeoutMs);
        QCOMPARE(tools.pages(), 8);
        QCOMPARE(tools.fileName(), QStringLiteral("chapters.pdf"));
        QCOMPARE(tools.sourceFolder().toLocalFile(), QFileInfo(PDF_FIXTURE).dir().absolutePath());
        tools.clear();
        QVERIFY(tools.sourceFolder().isEmpty());
        QVERIFY(tools.sectionFolderPath().isEmpty());
    }

    void exportCreatesNewFolderNextToSource()
    {
        QTemporaryDir dir;
        const auto source = dir.filePath("lecture.pdf");
        QVERIFY(QFile::copy(PDF_FIXTURE, source));
        PdfTools tools;
        tools.load(QUrl::fromLocalFile(source));
        QTRY_VERIFY_WITH_TIMEOUT(!tools.busy(), kAsyncTimeoutMs);
        QCOMPARE(tools.sourceFolder().toLocalFile(), QFileInfo(source).absolutePath());
        const auto expectedFolder = dir.filePath("lecture-sections");
        QCOMPARE(tools.sectionFolderPath(), expectedFolder);

        // Even a single individual section creates a new folder beside the source when alwaysCreateFolder is true.
        for (int repeat = 1; repeat <= 2; ++repeat) {
            tools.exportPdf(tools.sourceFolder(), PdfTools::Bookmark, "", true, {1}, 0, true);
            QTRY_VERIFY_WITH_TIMEOUT(!tools.busy(), kAsyncTimeoutMs);
            QVERIFY2(tools.message().startsWith("Saved to "), qPrintable(tools.message()));
            const auto outDir = tools.message().mid(9);
            QCOMPARE(outDir, repeat == 1 ? expectedFolder : expectedFolder + " (2)");
            QVERIFY(QFileInfo(outDir).isDir());
            const auto files = QDir(outDir).entryList({"*.pdf"}, QDir::Files);
            QCOMPARE(files.size(), 1);
            QCOMPARE(pageIds(QDir(outDir).filePath(files.first())), (QList<int>{2, 3, 4}));
        }
    }
};

QTEST_GUILESS_MAIN(PdfTest)
#include "PdfTest.moc"
