#include "storage/Note.h"
#include "storage/NoteRepository.h"

#include <QFile>
#include <QTemporaryDir>
#include <QtTest>

class NoteTest : public QObject
{
    Q_OBJECT
private slots:
    void exactMarkers()
    {
        const QByteArray input = "# 日本語\r\n\r\n1. [ ] Objective\r\n   - [X] Nested  \r\n"
                                 "\r\n- [ ] Third\r\n\r\n```md\r\n- [ ] Code\r\n```\r\n";
        const MarkdownDocument document(input);
        QCOMPARE(document.markers.size(), 3);
        QCOMPARE(document.completed, 1);
        QCOMPARE(document.markers[0], input.indexOf("[ ] Objective") + 1);
        QCOMPARE(document.markers[1], input.indexOf("[X] Nested") + 1);
        QCOMPARE(document.markers[2], input.indexOf("[ ] Third") + 1);
        QCOMPARE(document.html.count(document.actionPrefix), 3);
    }

    void scopedDraftRejectsWrongDocument()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto draft = directory.filePath("state/draft.json");
        {
            Note original(directory.filePath("a/note.md"), draft, 100);
            original.edit("Private contents\n");
            QVERIFY(original.hasRecoveryDraft());
            const auto permissions = QFile::permissions(draft);
            QVERIFY(!(permissions & (QFileDevice::ReadGroup | QFileDevice::ReadOther)));
        }
        Note wrong(directory.filePath("b/note.md"), draft, 100);
        QVERIFY(wrong.source().isEmpty());
        QVERIFY(wrong.readOnly());
        QVERIFY(wrong.flush());
        QVERIFY(QFile::exists(draft));
        Note recovered(directory.filePath("a/note.md"), draft, 100);
        QCOMPARE(recovered.source(), "Private contents\n");
    }

    void preservesBytesAndRejectsStaleActions()
    {
        QTemporaryDir directory;
        const auto path = directory.filePath("note.md");
        const auto draft = directory.filePath("state/draft.json");
        const QByteArray original = "# 😀\r\n\r\n- [ ] Same\r\n- [X] Same\r\n";
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(original), original.size());
        file.close();
        Note note(path, draft, 100);
        const auto action = note.preview().section("href=\"", 1).section('"', 0, 0);
        QVERIFY(note.activateTask(action));
        QVERIFY(!note.activateTask(action));
        QVERIFY(file.open(QIODevice::ReadOnly));
        auto expected = original;
        expected[original.indexOf("[ ]") + 1] = 'x';
        QCOMPARE(file.readAll(), expected);
        file.close();
        note.edit("# Changed\n\n- [ ] Task\n");
        QVERIFY(note.flush());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), "# Changed\r\n\r\n- [ ] Task\r\n");
    }

    void nestedImagesRenderOnlyAlternativeText()
    {
        const MarkdownDocument document("![*diagram* ![inner](nested.png)](outside.png)");
        QVERIFY(document.html.contains("diagram inner"));
        QVERIFY(!document.html.contains("<img"));
    }

    void invalidUtf8RemainsUntouched_data()
    {
        QTest::addColumn<QByteArray>("bytes");
        QTest::newRow("invalid byte") << QByteArray::fromHex("616263ff");
        QTest::newRow("truncated sequence") << QByteArray::fromHex("616263f09f");
    }

    void invalidUtf8RemainsUntouched()
    {
        QTemporaryDir directory;
        const auto path = directory.filePath("note.md");
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QFETCH(QByteArray, bytes);
        QCOMPARE(file.write(bytes), bytes.size());
        file.close();
        Note note(path, directory.filePath("draft.json"), 0);
        QVERIFY(note.readOnly());
        note.edit("Replacement");
        QVERIFY(note.flush());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QCOMPARE(file.readAll(), bytes);
    }

    void saveAndRecoverConflict()
    {
        QTemporaryDir directory;
        QVERIFY(directory.isValid());
        const auto path = directory.filePath("notes/note.md");
        const auto draft = directory.filePath("state/draft.md");
        {
            Note note(path, draft, 100);
            note.edit("- [ ] Task\n");
            QVERIFY(note.status().isEmpty());
            QVERIFY(note.flush());
            QVERIFY(note.status().isEmpty());
            const auto prefix = note.preview().section("href=\"", 1).section('"', 0, 0);
            QVERIFY(note.activateTask(prefix));
            QFile disk(path);
            QVERIFY(disk.open(QIODevice::ReadOnly));
            QCOMPARE(disk.readAll(), "- [x] Task\n");
            disk.close();
            note.edit("Local edits\n");
            QVERIFY(disk.open(QIODevice::WriteOnly | QIODevice::Truncate));
            QCOMPARE(disk.write("External edits\n"), 15);
            disk.close();
            QVERIFY(!note.flush());
            QVERIFY(note.conflict());
        }

        Note recovered(path, draft, 100);
        QVERIFY(recovered.conflict());
        QCOMPARE(recovered.source(), "Local edits\n");
        recovered.recoverCopy();
        QVERIFY(!recovered.conflict());
        QCOMPARE(recovered.source(), "External edits\n");
        const QDir notes(directory.filePath("notes"));
        const auto copies = notes.entryList({"recovered-*.md"}, QDir::Files);
        QCOMPARE(copies.size(), 1);
        QFile copy(notes.filePath(copies.first()));
        QVERIFY(copy.open(QIODevice::ReadOnly));
        QCOMPARE(copy.readAll(), "Local edits\n");
    }

    void blockSourceMapAndRangeEdits()
    {
        QTemporaryDir directory;
        const auto path = directory.filePath("note.md");
        const auto draft = directory.filePath("state/draft.json");
        const QByteArray original =
            "\xEF\xBB\xBF# Title\r\n\r\n"
            "[ref]: https://example.com\r\n\r\n"
            "See [ref].\r\n\r\n"
            "- [ ] One\r\n  - [x] Two\r\n\r\n"
            "<div>raw</div>\r\n\r\n"
            "```md\r\n- [ ] Code\r\n```\r\n";
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        QCOMPARE(file.write(original), original.size());
        file.close();

        Note note(path, draft, 0);
        const auto blocks = note.blocks();
        QVERIFY(blocks.size() >= 6);
        QCOMPARE(blocks[0].toMap()["raw"].toString(), "# Title");
        QCOMPARE(blocks[0].toMap()["start"].toLongLong(), 3LL);
        QVERIFY(blocks[0].toMap()["html"].toString().contains("<h1"));
        // Link reference definition gap is preserved and editable.
        QCOMPARE(blocks[1].toMap()["raw"].toString(), "[ref]: https://example.com");
        QVERIFY(!blocks[1].toMap()["rendered"].toBool());
        // Reference link resolves inside the standalone paragraph block.
        QVERIFY(blocks[2].toMap()["html"].toString().contains("https://example.com"));
        // Task list block carries the parser action link and flips only one marker byte.
        const auto listHtml = blocks[3].toMap()["html"].toString();
        const auto action = listHtml.section("href=\"", 1).section('"', 0, 0);
        QVERIFY(action.startsWith("zettick-task:"));
        QVERIFY(note.activateTask(action));
        QVERIFY(file.open(QIODevice::ReadOnly));
        auto expected = original;
        expected[original.indexOf("[ ] One") + 1] = 'x';
        QCOMPARE(file.readAll(), expected);
        file.close();
        // Raw HTML block is escaped safely rather than dropped or executed.
        QVERIFY(blocks[4].toMap()["html"].toString().contains("&lt;div&gt;raw&lt;/div&gt;"));
        QVERIFY(!blocks[4].toMap()["html"].toString().contains("<div>"));

        // Range replacement preserves BOM and CRLF.
        const auto updated = note.blocks();
        const auto res = note.replaceRange(updated[0].toMap()["start"].toLongLong(),
                                           updated[0].toMap()["end"].toLongLong(), "# Updated");
        QVERIFY(res["ok"].toBool());
        QVERIFY(note.flush());
        QVERIFY(file.open(QIODevice::ReadOnly));
        const auto saved = file.readAll();
        file.close();
        QVERIFY(saved.startsWith("\xEF\xBB\xBF# Updated\r\n\r\n"));

        // Empty append is a no-op; non-empty append adds CRLF separator.
        QVERIFY(!note.appendBlock("").value("ok").toBool());
        const auto appended = note.appendBlock("Tail");
        QVERIFY(appended["ok"].toBool());
        QVERIFY(note.flush());
        QVERIFY(file.open(QIODevice::ReadOnly));
        QVERIFY(file.readAll().endsWith("```\r\n\r\nTail"));
    }

    void revisionHistoryAndRestore()
    {
        QTemporaryDir directory;
        const auto path = directory.filePath("notes/note.md");
        const auto draft = directory.filePath("state/draft.json");
        const auto historyDir = directory.filePath("state/history");
        QVERIFY(QDir().mkpath(QFileInfo(path).absolutePath()));
        QFile file(path);
        QVERIFY(file.open(QIODevice::WriteOnly));
        file.write("v1\n");
        file.close();

        {
            Note note(path, draft, 0, historyDir);
            const auto dirPerms = QFile::permissions(historyDir);
            QVERIFY(!(dirPerms & (QFileDevice::ReadGroup | QFileDevice::ReadOther)));
            QCOMPARE(note.history().size(), 0);

            note.edit("v2\n");
            QVERIFY(note.flush());
            // First overwrite snapshots the pre-edit disk baseline "v1\n".
            QCOMPARE(note.history().size(), 1);
            const auto v1Id = note.history().first().toMap()["id"].toString();
            QCOMPARE(note.historyContent(v1Id), "v1\n");
            const auto perms = QFile::permissions(QDir(historyDir).filePath(v1Id));
            QVERIFY(!(perms & (QFileDevice::ReadGroup | QFileDevice::ReadOther)));

            // Rapid subsequent saves within 60 s do not spam snapshots.
            note.edit("v3\n");
            QVERIFY(note.flush());
            QCOMPARE(note.history().size(), 1);

            // Manual snapshot pins current content and deduplicates repeats.
            QVERIFY(note.saveSnapshot());
            QCOMPARE(note.history().size(), 2);
            const auto v3Id = note.history().first().toMap()["id"].toString();
            QVERIFY(note.history().first().toMap()["matchesCurrent"].toBool());
            QCOMPARE(note.historyContent(v3Id), "v3\n");
            QVERIFY(note.saveSnapshot());
            QCOMPARE(note.history().size(), 2);

            // Path traversal is rejected.
            QVERIFY(note.historyContent("../draft.json").isEmpty());
            QVERIFY(!note.restoreSnapshot("../draft.json"));

            // Restoring v1 keeps v3 in history and writes v1 to disk.
            note.edit("v4 unsaved\n");
            QVERIFY(note.restoreSnapshot(v1Id));
            QCOMPARE(note.source(), "v1\n");
            QVERIFY(file.open(QIODevice::ReadOnly));
            QCOMPARE(file.readAll(), "v1\n");
            file.close();
            QCOMPARE(note.history().size(), 3);
            QCOMPARE(note.historyContent(note.history().first().toMap()["id"].toString()), "v4 unsaved\n");
        }

        // Write a foreign-document snapshot into historyDir and confirm reload ignores it.
        QFile foreign(QDir(historyDir).filePath("9999999999999-abcdef012345.json"));
        QVERIFY(foreign.open(QIODevice::WriteOnly));
        foreign.write(R"({"schema":1,"document":"/other/note.md","timestampMs":9999999999999,"hash":"aaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaaa","source":"eA=="})");
        foreign.close();

        Note reloaded(path, draft, 0, historyDir);
        QCOMPARE(reloaded.history().size(), 3);

        // Pruning caps snapshots at 50 newest entries.
        for (int i = 0; i < 55; ++i) {
            reloaded.edit(QStringLiteral("entry %1\n").arg(i));
            QVERIFY(reloaded.saveSnapshot());
        }
        QCOMPARE(reloaded.history().size(), 50);
    }

    void repositoryLifecycle()
    {
        QTemporaryDir directory;
        const auto lib = directory.filePath("lib");
        const auto state = directory.filePath("state");
        QVERIFY(QDir().mkpath(lib + "/notes"));
        QFile initial(lib + "/notes/note.md");
        QVERIFY(initial.open(QIODevice::WriteOnly));
        initial.write("Original note\n");
        initial.close();
        QFile extra(lib + "/notes/additional.md");
        QVERIFY(extra.open(QIODevice::WriteOnly));
        extra.write("Existing second note\n");
        extra.close();
        QVERIFY(QFile::link(directory.filePath("outside.md"), lib + "/notes/link.md"));

        NoteRepository repo(lib, state, 0);
        QCOMPARE(repo.activeName(), QStringLiteral("note.md"));
        QCOMPARE(repo.notes().size(), 2); // Symlink is excluded.
        QCOMPARE(repo.activeNote()->source(), QStringLiteral("Original note\n"));

        // Invalid names and collisions are rejected.
        QVERIFY(repo.createNote("../escape").isEmpty());
        QVERIFY(repo.createNote(".hidden").isEmpty());
        QVERIFY(repo.createNote("sub/note").isEmpty());
        QVERIFY(repo.createNote("note").isEmpty());
        QVERIFY(!repo.openNote("link.md"));
        QVERIFY(!repo.deleteNote("link.md"));

        // Create default Untitled.md and custom-named note.
        const auto firstCreated = repo.createNote();
        QCOMPARE(firstCreated, QStringLiteral("Untitled.md"));
        QCOMPARE(repo.activeName(), QStringLiteral("Untitled.md"));
        repo.activeNote()->edit("Draft body\n");
        QVERIFY(repo.activeNote()->flush());
        QVERIFY(repo.activeNote()->saveSnapshot());
        QCOMPARE(repo.activeNote()->history().size(), 1);

        // Rename active note and verify history stays intact across rename.
        QVERIFY(repo.renameNote("Untitled.md", "note").isEmpty()); // Collision refused.
        const auto renamed = repo.renameNote("Untitled.md", "Study Plan");
        QCOMPARE(renamed, QStringLiteral("Study Plan.md"));
        QCOMPARE(repo.activeName(), QStringLiteral("Study Plan.md"));
        QCOMPARE(repo.activeNote()->source(), QStringLiteral("Draft body\n"));
        QCOMPARE(repo.activeNote()->history().size(), 1);
        QVERIFY(!QFileInfo::exists(lib + "/notes/Untitled.md"));
        QVERIFY(QFileInfo::exists(lib + "/notes/Study Plan.md"));

        // Open existing additional.md intact.
        QVERIFY(repo.openNote("additional.md"));
        QCOMPARE(repo.activeNote()->source(), QStringLiteral("Existing second note\n"));

        // Delete all notes and confirm no phantom file remains on disk.
        QVERIFY(repo.deleteNote("Study Plan.md"));
        QVERIFY(repo.deleteNote("note.md"));
        QVERIFY(repo.deleteNote("additional.md"));
        QCOMPARE(repo.notes().size(), 0);
        QVERIFY(!QFileInfo::exists(lib + "/notes/note.md"));
        QVERIFY(repo.activeNote()->source().isEmpty());
        QVERIFY(repo.flush());
        QVERIFY(!QFileInfo::exists(lib + "/notes/note.md"));
    }
};
QTEST_GUILESS_MAIN(NoteTest)
#include "NoteTest.moc"
