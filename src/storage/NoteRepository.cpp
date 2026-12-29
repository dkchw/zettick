#include "NoteRepository.h"

#include <QCryptographicHash>
#include <QDateTime>
#include <QDesktopServices>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QJsonDocument>
#include <QJsonObject>
#include <QSaveFile>
#include <QUrl>
#include <algorithm>
#include <cerrno>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
bool validNoteName(const QString &name)
{
    if (name.isEmpty() || name.startsWith(QLatin1Char('.'))
        || name == QLatin1String(".") || name == QLatin1String("..")
        || name.contains(QLatin1Char('/')) || name.contains(QLatin1Char('\\'))
        || !name.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive)
        || name.size() <= 3 || name.toUtf8().size() > 200) {
        return false;
    }
    for (const QChar ch : name) {
        if (ch.unicode() < 0x20 || ch.unicode() == 0x7F) {
            return false;
        }
    }
    return true;
}

QString normalizeNoteName(const QString &input)
{
    auto name = input.trimmed();
    if (name.isEmpty()) {
        return {};
    }
    if (!name.endsWith(QStringLiteral(".md"), Qt::CaseInsensitive)) {
        name += QStringLiteral(".md");
    }
    return validNoteName(name) ? name : QString();
}

QString noteId(const QString &name)
{
    return QString::fromLatin1(
        QCryptographicHash::hash(name.toUtf8(), QCryptographicHash::Sha256).toHex()).left(24);
}

void migrateHistoryDir(const QString &oldDir, const QString &newDir,
                       const QString &oldPath, const QString &newPath)
{
    if (oldDir == newDir || !QFileInfo(oldDir).isDir() || QFileInfo(oldDir).isSymLink()
        || QFileInfo::exists(newDir) || QFileInfo(newDir).isSymLink()) {
        return;
    }
    if (!QDir().mkpath(newDir)) {
        return;
    }
    QFile::setPermissions(newDir,
        QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    const QDir source(oldDir);
    const auto files = source.entryList({QStringLiteral("*.json")}, QDir::Files);
    bool allCopied = true;
    for (const auto &entry : files) {
        const auto from = source.filePath(entry);
        if (QFileInfo(from).isSymLink()) {
            allCopied = false;
            continue;
        }
        QFile file(from);
        if (!file.open(QIODevice::ReadOnly)) {
            allCopied = false;
            continue;
        }
        auto obj = QJsonDocument::fromJson(file.readAll()).object();
        file.close();
        if (obj.value("document").toString() != oldPath) {
            continue;
        }
        obj.insert("document", newPath);
        QSaveFile out(QDir(newDir).filePath(entry));
        out.setDirectWriteFallback(false);
        const auto bytes = QJsonDocument(obj).toJson(QJsonDocument::Compact);
        if (!out.open(QIODevice::WriteOnly)
            || !out.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)
            || out.write(bytes) != bytes.size() || !out.commit()) {
            allCopied = false;
        }
    }
    if (allCopied) {
        QDir(oldDir).removeRecursively();
    }
}

void removeHistoryDir(const QString &dirPath)
{
    if (QFileInfo::exists(dirPath) && !QFileInfo(dirPath).isSymLink()) {
        QDir(dirPath).removeRecursively();
    }
}
}

NoteRepository::NoteRepository(const QString &libraryDir, const QString &stateDir, int saveDelay,
                               const QString &initialNote, QObject *parent)
    : QObject(parent)
    , m_notesDir(libraryDir + QStringLiteral("/notes"))
    , m_stateDir(stateDir)
    , m_saveDelay(saveDelay)
{
    QDir().mkpath(m_notesDir);
    QDir().mkpath(m_stateDir + QStringLiteral("/drafts"));
    QDir().mkpath(m_stateDir + QStringLiteral("/history"));
    QFile::setPermissions(m_stateDir + QStringLiteral("/drafts"),
        QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    QFile::setPermissions(m_stateDir + QStringLiteral("/history"),
        QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
    m_watcher.addPath(m_notesDir);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &NoteRepository::refresh);
    refresh();

    QString target = validNoteName(initialNote) ? initialNote : QStringLiteral("note.md");
    const auto targetPath = QDir(m_notesDir).filePath(target);
    if (!QFileInfo::exists(targetPath) && !m_notes.isEmpty()) {
        target = m_notes.constFirst().toMap().value(QStringLiteral("name")).toString();
    }
    switchTo(target);
}

NoteRepository::~NoteRepository() = default;

QString NoteRepository::draftPathFor(const QString &name) const
{
    if (name == QLatin1String("note.md")) {
        return m_stateDir + QStringLiteral("/checklist-draft.json");
    }
    if (name == QLatin1String("additional.md")) {
        return m_stateDir + QStringLiteral("/companion-draft.json");
    }
    return m_stateDir + QStringLiteral("/drafts/") + noteId(name) + QStringLiteral(".json");
}

QString NoteRepository::historyDirFor(const QString &name) const
{
    if (name == QLatin1String("note.md")) {
        return m_stateDir + QStringLiteral("/history/checklist");
    }
    if (name == QLatin1String("additional.md")) {
        return m_stateDir + QStringLiteral("/history/companion");
    }
    return m_stateDir + QStringLiteral("/history/") + noteId(name);
}

void NoteRepository::setMessage(const QString &message)
{
    if (m_message != message) {
        m_message = message;
        emit messageChanged();
    }
}

bool NoteRepository::dirty() const
{
    return m_activeNote && m_activeNote->dirty();
}

bool NoteRepository::hasRecoveryDraft() const
{
    return !m_activeNote || !m_activeNote->dirty() || m_activeNote->hasRecoveryDraft();
}

void NoteRepository::switchTo(const QString &name)
{
    const auto filePath = QDir(m_notesDir).filePath(name);
    auto next = std::make_unique<Note>(filePath, draftPathFor(name), m_saveDelay, historyDirFor(name));
    auto *previous = m_activeNote.release();
    m_activeNote = std::move(next);
    m_activeName = name;
    emit activeNoteChanged();
    if (previous) {
        previous->deleteLater();
    }
}

QString NoteRepository::nextUntitledName() const
{
    for (int i = 1; ; ++i) {
        const auto name = i == 1 ? QStringLiteral("Untitled.md")
                                 : QStringLiteral("Untitled %1.md").arg(i);
        if (!QFileInfo::exists(QDir(m_notesDir).filePath(name))) {
            return name;
        }
    }
}

void NoteRepository::refresh()
{
    QVector<QFileInfo> entries;
    const QDir dir(m_notesDir);
    if (dir.exists() && !QFileInfo(m_notesDir).isSymLink()) {
        for (const auto &info : dir.entryInfoList(QDir::Files)) {
            if (!info.isSymLink() && validNoteName(info.fileName())) {
                entries.append(info);
            }
        }
    }
    std::sort(entries.begin(), entries.end(), [](const QFileInfo &a, const QFileInfo &b) {
        const auto ta = a.lastModified().toMSecsSinceEpoch();
        const auto tb = b.lastModified().toMSecsSinceEpoch();
        if (ta != tb) {
            return ta > tb;
        }
        return a.fileName().compare(b.fileName(), Qt::CaseInsensitive) < 0;
    });
    QVariantList list;
    list.reserve(entries.size());
    for (const auto &info : entries) {
        list.append(QVariantMap{
            {QStringLiteral("name"), info.fileName()},
            {QStringLiteral("stem"), info.completeBaseName()},
            {QStringLiteral("modifiedMs"), info.lastModified().toMSecsSinceEpoch()},
            {QStringLiteral("sizeBytes"), static_cast<qlonglong>(info.size())},
        });
    }
    m_notes = list;
    emit notesChanged();
}

bool NoteRepository::openNote(const QString &name)
{
    if (!validNoteName(name)) {
        setMessage(tr("Invalid note name."));
        return false;
    }
    const auto path = QDir(m_notesDir).filePath(name);
    if (QFileInfo(path).isSymLink()) {
        setMessage(tr("Symbolic links cannot be opened."));
        return false;
    }
    if (name == m_activeName) {
        setMessage({});
        return true;
    }
    if (m_activeNote && !m_activeNote->flush()) {
        setMessage(tr("Resolve or save changes to %1 before switching notes.").arg(m_activeName));
        return false;
    }
    switchTo(name);
    setMessage({});
    refresh();
    return true;
}

QString NoteRepository::createNote(const QString &requestedName)
{
    if (m_activeNote && !m_activeNote->flush()) {
        setMessage(tr("Resolve or save changes to %1 before creating a note.").arg(m_activeName));
        return {};
    }
    const auto name = requestedName.trimmed().isEmpty()
        ? nextUntitledName() : normalizeNoteName(requestedName);
    if (name.isEmpty()) {
        setMessage(tr("Enter a valid note name without slashes or leading dots."));
        return {};
    }
    const auto path = QDir(m_notesDir).filePath(name);
    const auto encoded = QFile::encodeName(path);
    const int fd = ::open(encoded.constData(), O_WRONLY | O_CREAT | O_EXCL | O_NOFOLLOW | O_CLOEXEC,
                          S_IRUSR | S_IWUSR);
    if (fd < 0) {
        setMessage(errno == EEXIST
            ? tr("A note named \"%1\" already exists.").arg(name)
            : tr("Could not create \"%1\".").arg(name));
        return {};
    }
    ::close(fd);
    refresh();
    switchTo(name);
    setMessage({});
    return name;
}

QString NoteRepository::renameNote(const QString &oldName, const QString &newNameInput)
{
    if (!validNoteName(oldName)) {
        setMessage(tr("Invalid note name."));
        return {};
    }
    const auto newName = normalizeNoteName(newNameInput);
    if (newName.isEmpty()) {
        setMessage(tr("Enter a valid note name without slashes or leading dots."));
        return {};
    }
    if (oldName == newName) {
        setMessage({});
        return newName;
    }
    const auto oldPath = QDir(m_notesDir).filePath(oldName);
    const auto newPath = QDir(m_notesDir).filePath(newName);
    if (QFileInfo(oldPath).isSymLink() || !QFileInfo(oldPath).isFile()) {
        setMessage(tr("Could not find \"%1\".").arg(oldName));
        return {};
    }
    const bool renamingActive = (oldName == m_activeName);
    if (renamingActive && m_activeNote && !m_activeNote->flush()) {
        setMessage(tr("Resolve or save changes to %1 before renaming it.").arg(oldName));
        return {};
    }
    if (::renameat2(AT_FDCWD, QFile::encodeName(oldPath).constData(),
                    AT_FDCWD, QFile::encodeName(newPath).constData(), RENAME_NOREPLACE) != 0) {
        setMessage(errno == EEXIST
            ? tr("A note named \"%1\" already exists.").arg(newName)
            : tr("Could not rename \"%1\".").arg(oldName));
        return {};
    }
    const auto oldDraft = draftPathFor(oldName);
    if (QFileInfo::exists(oldDraft) && !QFileInfo(oldDraft).isSymLink()) {
        QFile::remove(oldDraft);
    }
    migrateHistoryDir(historyDirFor(oldName), historyDirFor(newName), oldPath, newPath);
    refresh();
    if (renamingActive) {
        switchTo(newName);
    }
    setMessage({});
    return newName;
}

bool NoteRepository::deleteNote(const QString &name)
{
    if (!validNoteName(name)) {
        setMessage(tr("Invalid note name."));
        return false;
    }
    const auto path = QDir(m_notesDir).filePath(name);
    if (QFileInfo(path).isSymLink() || !QFileInfo(path).isFile()) {
        setMessage(tr("Could not delete \"%1\".").arg(name));
        return false;
    }
    if (!QFile::remove(path)) {
        setMessage(tr("Could not delete \"%1\".").arg(name));
        return false;
    }
    const auto draft = draftPathFor(name);
    if (QFileInfo::exists(draft) && !QFileInfo(draft).isSymLink()) {
        QFile::remove(draft);
    }
    removeHistoryDir(historyDirFor(name));
    refresh();
    if (name == m_activeName) {
        const auto next = m_notes.isEmpty()
            ? QStringLiteral("note.md")
            : m_notes.constFirst().toMap().value(QStringLiteral("name")).toString();
        switchTo(next);
    }
    setMessage({});
    return true;
}

void NoteRepository::openNotesFolder() const
{
    QDesktopServices::openUrl(QUrl::fromLocalFile(m_notesDir));
}

bool NoteRepository::flush()
{
    const bool ok = !m_activeNote || m_activeNote->flush();
    refresh();
    return ok;
}
