#pragma once

#include "Note.h"

#include <QFileSystemWatcher>
#include <QObject>
#include <QVariantList>
#include <memory>

class NoteRepository : public QObject
{
    Q_OBJECT
    Q_PROPERTY(QString notesDir READ notesDir CONSTANT)
    Q_PROPERTY(QVariantList notes READ notes NOTIFY notesChanged)
    Q_PROPERTY(Note *activeNote READ activeNote NOTIFY activeNoteChanged)
    Q_PROPERTY(QString activeName READ activeName NOTIFY activeNoteChanged)
    Q_PROPERTY(bool dirty READ dirty NOTIFY activeNoteChanged)
    Q_PROPERTY(bool hasRecoveryDraft READ hasRecoveryDraft NOTIFY activeNoteChanged)
    Q_PROPERTY(QString message READ message NOTIFY messageChanged)

public:
    NoteRepository(const QString &libraryDir, const QString &stateDir, int saveDelay,
                   const QString &initialNote = {}, QObject *parent = nullptr);
    ~NoteRepository() override;

    QString notesDir() const { return m_notesDir; }
    QVariantList notes() const { return m_notes; }
    Note *activeNote() const { return m_activeNote.get(); }
    QString activeName() const { return m_activeName; }
    bool dirty() const;
    bool hasRecoveryDraft() const;
    QString message() const { return m_message; }

    Q_INVOKABLE bool openNote(const QString &name);
    Q_INVOKABLE QString createNote(const QString &requestedName = {});
    Q_INVOKABLE QString renameNote(const QString &oldName, const QString &newName);
    Q_INVOKABLE bool deleteNote(const QString &name);
    Q_INVOKABLE void openNotesFolder() const;
    Q_INVOKABLE bool flush();
    Q_INVOKABLE void refresh();

signals:
    void notesChanged();
    void activeNoteChanged();
    void messageChanged();

private:
    QString draftPathFor(const QString &name) const;
    QString historyDirFor(const QString &name) const;
    void setMessage(const QString &message);
    void switchTo(const QString &name);
    QString nextUntitledName() const;

    QString m_notesDir;
    QString m_stateDir;
    int m_saveDelay = 500;
    QString m_activeName;
    std::unique_ptr<Note> m_activeNote;
    QVariantList m_notes;
    QFileSystemWatcher m_watcher;
    QString m_message;
};
