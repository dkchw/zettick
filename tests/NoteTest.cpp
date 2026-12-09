#include "storage/Note.h"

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
};
QTEST_GUILESS_MAIN(NoteTest)
#include "NoteTest.moc"
