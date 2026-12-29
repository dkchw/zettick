#include "Note.h"

#include <QDir>
#include <QDateTime>
#include <QCryptographicHash>
#include <QJsonDocument>
#include <QJsonObject>
#include <QRegularExpression>
#include <QStringDecoder>
#include <QClipboard>
#include <QGuiApplication>
#include <QFile>
#include <QFileInfo>
#include <QSaveFile>
#include <QQuickTextDocument>
#include <QTextBlock>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextList>
#include <QFontMetricsF>
#include <QSet>
#include <QUuid>
#include <algorithm>
#include <optional>
#include <fcntl.h>
#include <sys/stat.h>
#include <unistd.h>

namespace {
constexpr int kMaxHistoryEntries = 50;
constexpr qint64 kHistoryIntervalMs = 60 * 1000;

QByteArray detectLineEnding(const QByteArray &source)
{
    auto body = source;
    if (body.startsWith("\xEF\xBB\xBF")) {
        body.remove(0, 3);
    }
    if (body.contains('\r')) {
        if (body.contains("\r\n")) {
            body.replace("\r\n", "");
            if (!body.contains('\r') && !body.contains('\n')) {
                return "\r\n";
            }
        } else if (!body.contains('\n')) {
            return "\r";
        }
    }
    return "\n";
}

QByteArray applyLineEnding(const QString &text, const QByteArray &eol)
{
    auto bytes = text.toUtf8();
    if (eol != "\n") {
        bytes.replace("\n", eol);
    }
    return bytes;
}

QString snapshotSummary(const QByteArray &bytes)
{
    auto text = QString::fromUtf8(bytes);
    if (text.startsWith(QChar(0xFEFF))) {
        text.remove(0, 1);
    }
    for (const auto &line : text.split(QRegularExpression(QStringLiteral("\r\n|\r|\n")))) {
        const auto trimmed = line.simplified();
        if (!trimmed.isEmpty()) {
            return trimmed.left(80);
        }
    }
    return Note::tr("(Empty note)");
}

bool validSnapshotId(const QString &id)
{
    static const QRegularExpression pattern(QStringLiteral(R"(^[0-9]+-[0-9a-f]{12}\.json$)"));
    return pattern.match(id).hasMatch();
}
std::optional<QByteArray> readFile(const QString &path)
{
    if (QFileInfo(QFileInfo(path).absolutePath()).isSymLink()) {
        return std::nullopt;
    }
    const auto name = QFile::encodeName(path);
    const int descriptor = ::open(name.constData(), O_RDONLY | O_NOFOLLOW | O_NONBLOCK | O_CLOEXEC);
    if (descriptor < 0) {
        return std::nullopt;
    }
    struct stat metadata {};
    QFile file;
    if (::fstat(descriptor, &metadata) != 0 || !S_ISREG(metadata.st_mode)
        || !file.open(descriptor, QIODevice::ReadOnly, QFileDevice::AutoCloseHandle)) {
        ::close(descriptor);
        return std::nullopt;
    }
    auto data = file.readAll();
    if (file.error() != QFile::NoError) {
        return std::nullopt;
    }
    return data;
}

bool writeFile(const QString &path, const QByteArray &data, bool privateFile = false)
{
    QSaveFile file(path);
    file.setDirectWriteFallback(false);
    if (QFileInfo(path).isSymLink() || QFileInfo(QFileInfo(path).absolutePath()).isSymLink()
        || !file.open(QIODevice::WriteOnly)) {
        return false;
    }
    if (privateFile && !file.setPermissions(QFileDevice::ReadOwner | QFileDevice::WriteOwner)) {
        return false;
    }
    return file.write(data) == data.size() && file.commit();
}

bool validUtf8(const QByteArray &bytes)
{
    QStringDecoder decoder(QStringDecoder::Utf8, QStringConverter::Flag::Stateless);
    const QString decoded = decoder(bytes);
    return !decoder.hasError();
}

QString digest(const QByteArray &bytes)
{
    return QString::fromLatin1(QCryptographicHash::hash(bytes, QCryptographicHash::Sha256).toHex());
}

}

Note::Note(const QString &path, const QString &draftPath, int saveDelay, const QString &historyDir)
    : m_path(path), m_draftPath(draftPath), m_historyDir(historyDir)
{
    bool directoriesReady = QDir().mkpath(QFileInfo(path).absolutePath())
        && QDir().mkpath(QFileInfo(draftPath).absolutePath());
    if (!m_historyDir.isEmpty()) {
        if (!QFileInfo(m_historyDir).isSymLink() && QDir().mkpath(m_historyDir)) {
            QFile::setPermissions(m_historyDir,
                QFileDevice::ReadOwner | QFileDevice::WriteOwner | QFileDevice::ExeOwner);
            loadHistory();
        } else {
            m_historyDir.clear();
        }
    }
    m_watcher.addPath(QFileInfo(path).absolutePath());
    connect(&m_watcher, &QFileSystemWatcher::fileChanged, this, &Note::refreshDisk);
    connect(&m_watcher, &QFileSystemWatcher::directoryChanged, this, &Note::refreshDisk);
    m_saveTimer.setSingleShot(true);
    m_saveTimer.setInterval(saveDelay);
    connect(&m_saveTimer, &QTimer::timeout, this, &Note::flush);
    refreshDisk();
    if (!directoriesReady) {
        updateStatus(tr("Could not create the note storage directories."));
    }
    if (QFileInfo::exists(m_draftPath) || QFileInfo(m_draftPath).isSymLink()) {
        const auto draft = readDraft();
        if (!draft) {
            m_draftBlocked = true;
            updateStatus(tr("An unrecognized recovery file was preserved. Move it aside before editing."));
        } else if (*draft != m_saved) {
            m_source = *draft;
            m_conflict = true;
            updateDocument();
            emit reloaded();
            updateStatus(tr("An unsaved draft was recovered. Save it as a separate Markdown file."));
        }
    }
}

QString Note::fileName() const
{
    return QFileInfo(m_path).fileName();
}

QVariantList Note::blocks() const
{
    QVariantList result;
    result.reserve(m_document.blocks.size());
    for (const auto &block : m_document.blocks) {
        auto raw = QString::fromUtf8(m_source.constData() + block.start, block.end - block.start);
        raw.replace(QStringLiteral("\r\n"), QStringLiteral("\n")).replace(QLatin1Char('\r'), QLatin1Char('\n'));
        result.append(QVariantMap{
            {QStringLiteral("start"), static_cast<qlonglong>(block.start)},
            {QStringLiteral("end"), static_cast<qlonglong>(block.end)},
            {QStringLiteral("html"), block.html},
            {QStringLiteral("raw"), raw},
            {QStringLiteral("rendered"), block.rendered},
        });
    }
    return result;
}

QVariantList Note::history() const
{
    const auto currentHash = digest(m_source);
    QVariantList result;
    result.reserve(m_history.size());
    for (const auto &entry : m_history) {
        result.append(QVariantMap{
            {QStringLiteral("id"), entry.id},
            {QStringLiteral("timestampMs"), entry.timestampMs},
            {QStringLiteral("label"), QDateTime::fromMSecsSinceEpoch(entry.timestampMs)
                .toLocalTime().toString(QStringLiteral("yyyy-MM-dd HH:mm:ss"))},
            {QStringLiteral("summary"), entry.summary},
            {QStringLiteral("sizeBytes"), static_cast<qlonglong>(entry.sizeBytes)},
            {QStringLiteral("matchesCurrent"), entry.hash == currentHash},
        });
    }
    return result;
}

void Note::loadHistory()
{
    m_history.clear();
    if (m_historyDir.isEmpty() || QFileInfo(m_historyDir).isSymLink()) {
        return;
    }
    const QDir dir(m_historyDir);
    const auto files = dir.entryList({QStringLiteral("*.json")}, QDir::Files);
    for (const auto &name : files) {
        if (!validSnapshotId(name)) {
            continue;
        }
        const auto fullPath = dir.filePath(name);
        if (QFileInfo(fullPath).isSymLink()) {
            continue;
        }
        const auto raw = readFile(fullPath);
        if (!raw) {
            continue;
        }
        const auto object = QJsonDocument::fromJson(*raw).object();
        if (object.value("schema").toInt() != 1 || object.value("document").toString() != m_path
            || !object.value("source").isString() || object.value("hash").toString().size() != 64) {
            continue;
        }
        const auto decoded = QByteArray::fromBase64Encoding(
            object.value("source").toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
        if (!decoded || !validUtf8(decoded.decoded) || digest(decoded.decoded) != object.value("hash").toString()) {
            continue;
        }
        m_history.append({
            name,
            object.value("timestampMs").toInteger(),
            object.value("hash").toString(),
            decoded.decoded.size(),
            snapshotSummary(decoded.decoded),
        });
    }
    std::sort(m_history.begin(), m_history.end(), [](const SnapshotMeta &a, const SnapshotMeta &b) {
        if (a.timestampMs != b.timestampMs) {
            return a.timestampMs > b.timestampMs;
        }
        return a.id > b.id;
    });
}

bool Note::recordSnapshot(const QByteArray &bytes, bool force)
{
    if (m_historyDir.isEmpty() || QFileInfo(m_historyDir).isSymLink()) {
        return false;
    }
    const auto hash = digest(bytes);
    if (!m_history.isEmpty() && m_history.constFirst().hash == hash) {
        return true;
    }
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    if (!force && !m_history.isEmpty() && (now - m_history.constFirst().timestampMs) < kHistoryIntervalMs) {
        return false;
    }
    const qint64 ts = m_history.isEmpty() ? now : qMax(now, m_history.constFirst().timestampMs + 1);
    const auto id = QStringLiteral("%1-%2.json").arg(ts).arg(hash.left(12));
    const QJsonObject payload{
        {"schema", 1}, {"document", m_path}, {"timestampMs", ts},
        {"hash", hash}, {"source", QString::fromLatin1(bytes.toBase64())},
    };
    const auto fullPath = QDir(m_historyDir).filePath(id);
    if (!writeFile(fullPath, QJsonDocument(payload).toJson(QJsonDocument::Compact), true)) {
        return false;
    }
    m_history.prepend({id, ts, hash, bytes.size(), snapshotSummary(bytes)});
    pruneHistory();
    emit historyChanged();
    return true;
}

void Note::pruneHistory()
{
    if (m_historyDir.isEmpty()) {
        return;
    }
    const QDir dir(m_historyDir);
    while (m_history.size() > kMaxHistoryEntries) {
        const auto oldest = m_history.takeLast();
        if (validSnapshotId(oldest.id)) {
            QFile::remove(dir.filePath(oldest.id));
        }
    }
}

std::optional<QByteArray> Note::readSnapshot(const QString &id) const
{
    if (m_historyDir.isEmpty() || !validSnapshotId(id) || QFileInfo(m_historyDir).isSymLink()) {
        return std::nullopt;
    }
    const auto fullPath = QDir(m_historyDir).filePath(id);
    if (QFileInfo(fullPath).isSymLink()) {
        return std::nullopt;
    }
    const auto raw = readFile(fullPath);
    if (!raw) {
        return std::nullopt;
    }
    const auto object = QJsonDocument::fromJson(*raw).object();
    if (object.value("schema").toInt() != 1 || object.value("document").toString() != m_path
        || !object.value("source").isString() || object.value("hash").toString().size() != 64) {
        return std::nullopt;
    }
    const auto decoded = QByteArray::fromBase64Encoding(
        object.value("source").toString().toLatin1(), QByteArray::AbortOnBase64DecodingErrors);
    if (!decoded || !validUtf8(decoded.decoded) || digest(decoded.decoded) != object.value("hash").toString()) {
        return std::nullopt;
    }
    return decoded.decoded;
}

QString Note::historyContent(const QString &id) const
{
    const auto bytes = readSnapshot(id);
    return bytes ? QString::fromUtf8(*bytes) : QString();
}

bool Note::saveSnapshot()
{
    if (readOnly() || m_historyDir.isEmpty()) {
        return false;
    }
    if (m_diskExisted && !m_baselineSnapshotted && !m_saved.isEmpty() && m_saved != m_source) {
        recordSnapshot(m_saved, true);
        m_baselineSnapshotted = true;
    }
    return recordSnapshot(m_source, true);
}

bool Note::restoreSnapshot(const QString &id)
{
    if (readOnly() || m_conflict) {
        return false;
    }
    const auto bytes = readSnapshot(id);
    if (!bytes) {
        return false;
    }
    if (*bytes == m_source) {
        return true;
    }
    if (!m_historyDir.isEmpty()) {
        if (m_diskExisted && !m_baselineSnapshotted && !m_saved.isEmpty() && m_saved != m_source) {
            recordSnapshot(m_saved, true);
            m_baselineSnapshotted = true;
        }
        if (!recordSnapshot(m_source, true)) {
            updateStatus(tr("Could not back up the current note before restoring."));
            return false;
        }
    }
    m_source = *bytes;
    updateDocument();
    emit reloaded();
    if (!writeDraft()) {
        updateStatus(tr("Could not write a recovery draft."));
    }
    flush();
    emit historyChanged();
    return !m_conflict;
}

std::optional<QByteArray> Note::readDraft() const
{
    if (QFileInfo(m_draftPath).isSymLink()) {
        return std::nullopt;
    }
    const auto raw = readFile(m_draftPath);
    if (!raw) {
        return std::nullopt;
    }
    const auto object = QJsonDocument::fromJson(*raw).object();
    if (object.value("schema").toInt() != 1 || object.value("document").toString() != m_path
        || !object.value("source").isString() || !object.value("basePresent").isBool()
        || object.value("baseHash").toString().size() != 64 || !object.value("revision").isString()) {
        return std::nullopt;
    }
    const auto decoded = QByteArray::fromBase64Encoding(object.value("source").toString().toLatin1(),
                                                       QByteArray::AbortOnBase64DecodingErrors);
    if (!decoded || !validUtf8(decoded.decoded)) {
        return std::nullopt;
    }
    return decoded.decoded;
}

bool Note::writeDraft() const
{
    const QJsonObject draft{
        {"schema", 1}, {"document", m_path}, {"revision", QString::number(m_revision)},
        {"baseHash", digest(m_saved)}, {"basePresent", m_diskExisted},
        {"source", QString::fromLatin1(m_source.toBase64())},
    };
    return !m_draftBlocked && writeFile(m_draftPath, QJsonDocument(draft).toJson(QJsonDocument::Compact), true);
}

void Note::removeDraft()
{
    if (!m_draftBlocked) {
        QFile::remove(m_draftPath);
    }
}

bool Note::hasRecoveryDraft() const
{
    return readDraft() == std::optional(m_source);
}

void Note::updateDocument()
{
    ++m_revision;
    m_document = MarkdownDocument(m_source);
    emit changed();
}

void Note::updateStatus(const QString &status)
{
    m_status = status;
    emit statusChanged();
}

void Note::watchFile()
{
    if (QFileInfo::exists(m_path) && !m_watcher.files().contains(m_path)) {
        m_watcher.addPath(m_path);
    }
}

void Note::refreshDisk()
{
    watchFile();
    const bool exists = QFileInfo::exists(m_path);
    const auto data = readFile(m_path);
    if (QFileInfo(m_path).isSymLink() || (exists && (!data || !validUtf8(*data)))) {
        m_readOnly = true;
        updateStatus(tr("The Markdown file is unreadable, is a symbolic link, or is invalid UTF-8. It was left untouched."));
        return;
    }
    m_readOnly = false;
    const auto disk = data.value_or(QByteArray());
    if (disk == m_saved && exists == m_diskExisted) {
        return;
    }
    if (m_conflict || m_source != m_saved) {
        m_conflict = true;
        updateStatus(tr("The Markdown file changed on disk. Save your edits as a separate file."));
        return;
    }
    m_source = m_saved = disk;
    m_diskExisted = exists;
    m_baselineSnapshotted = false;
    updateDocument();
    emit reloaded();
    emit historyChanged();
    updateStatus(exists ? QString() : tr("The Markdown file was removed."));
}

void Note::copySource() const
{
    QGuiApplication::clipboard()->setText(source());
}

void Note::edit(const QString &text)
{
    if (readOnly()) {
        return;
    }
    auto bytes = applyLineEnding(text, detectLineEnding(m_source));
    if (m_source.startsWith("\xEF\xBB\xBF")) {
        bytes.prepend("\xEF\xBB\xBF");
    }
    if (bytes == m_source) {
        return;
    }
    m_source = bytes;
    updateDocument();
    emit historyChanged();
    if (!writeDraft()) {
        updateStatus(tr("Could not write a recovery draft."));
    } else if (!m_conflict) {
        updateStatus({});
    }
    if (!m_conflict) {
        m_saveTimer.start();
    }
}

QVariantMap Note::replaceRange(qlonglong start, qlonglong end, const QString &text)
{
    if (readOnly() || start < 0 || end < start || end > m_source.size()) {
        return {{QStringLiteral("ok"), false}};
    }
    const auto newBytes = applyLineEnding(text, detectLineEnding(m_source));
    if (newBytes == m_source.mid(start, end - start)) {
        return {
            {QStringLiteral("ok"), true},
            {QStringLiteral("start"), start},
            {QStringLiteral("end"), end},
        };
    }
    m_source.replace(start, end - start, newBytes);
    updateDocument();
    emit historyChanged();
    if (!writeDraft()) {
        updateStatus(tr("Could not write a recovery draft."));
    } else if (!m_conflict) {
        updateStatus({});
    }
    if (!m_conflict) {
        m_saveTimer.start();
    }
    return {
        {QStringLiteral("ok"), true},
        {QStringLiteral("start"), start},
        {QStringLiteral("end"), static_cast<qlonglong>(start + newBytes.size())},
    };
}

QVariantMap Note::appendBlock(const QString &text)
{
    if (readOnly() || text.isEmpty()) {
        return {{QStringLiteral("ok"), false}};
    }
    const auto eol = detectLineEnding(m_source);
    const auto newBytes = applyLineEnding(text, eol);
    const qsizetype bodyStart = m_source.startsWith("\xEF\xBB\xBF") ? 3 : 0;
    QByteArray separator;
    if (m_source.size() > bodyStart) {
        if (m_source.endsWith(eol + eol) || m_source.endsWith("\n\n") || m_source.endsWith("\r\r")) {
            separator.clear();
        } else if (m_source.endsWith(eol) || m_source.endsWith('\n') || m_source.endsWith('\r')) {
            separator = eol;
        } else {
            separator = eol + eol;
        }
    }
    const qsizetype start = m_source.size() + separator.size();
    m_source += separator;
    m_source += newBytes;
    updateDocument();
    emit historyChanged();
    if (!writeDraft()) {
        updateStatus(tr("Could not write a recovery draft."));
    } else if (!m_conflict) {
        updateStatus({});
    }
    if (!m_conflict) {
        m_saveTimer.start();
    }
    return {
        {QStringLiteral("ok"), true},
        {QStringLiteral("start"), static_cast<qlonglong>(start)},
        {QStringLiteral("end"), static_cast<qlonglong>(m_source.size())},
    };
}

void Note::copySelection(const QString &selection) const
{
    if (!selection.isEmpty()) {
        QGuiApplication::clipboard()->setText(selection);
    }
}

void Note::copyUnfinished() const
{
    QByteArray result;
    for (const auto marker : m_document.markers) {
        if (marker < 0 || m_source[marker] != ' ') {
            continue;
        }
        auto end = marker;
        while (end < m_source.size() && m_source[end] != '\r' && m_source[end] != '\n') {
            ++end;
        }
        result += "- [ ]" + m_source.mid(marker + 2, end - marker - 2) + '\n';
    }
    if (!result.isEmpty()) {
        QGuiApplication::clipboard()->setText(QString::fromUtf8(result));
    }
}

QVariantList Note::taskTargets(QObject *quickDocument, qreal gutter) const
{
    const auto *quick = qobject_cast<QQuickTextDocument *>(quickDocument);
    QVariantList targets;
    if (!quick || !quick->textDocument()) {
        return targets;
    }
    auto *document = quick->textDocument();
    document->setIndentWidth(gutter);
    QVector<QTextBlock> tasks;
    QSet<QTextList *> orderedLists;
    for (auto block = document->begin(); block.isValid(); block = block.next()) {
        const auto marker = block.blockFormat().marker();
        if (marker == QTextBlockFormat::MarkerType::NoMarker || !block.textList() || block.length() < 2) {
            continue;
        }
        QTextCursor cursor(block);
        cursor.setPosition(block.position() + 1);
        const auto action = cursor.charFormat().anchorHref();
        if (!action.startsWith(m_document.actionPrefix)) {
            continue;
        }
        const auto label = block.text().mid(1);
        targets.append(QVariantMap{
            {"position", block.position()}, {"taskAction", action}, {"rtl", block.textDirection() == Qt::RightToLeft},
            {"label", label.trimmed()}, {"done", marker == QTextBlockFormat::MarkerType::Checked},
        });
        tasks.append(block);
        if (block.textList()->format().style() <= QTextListFormat::ListDecimal) {
            orderedLists.insert(block.textList());
        }
    }

    // Once task items leave a numbered list, Qt would renumber the remaining items.
    // Retain the start number of each ordinary run before detaching its tasks.
    for (auto *list : orderedLists) {
        QVector<QTextBlock> items;
        for (int i = 0; i < list->count(); ++i) {
            items.append(list->item(i));
        }
        const auto format = list->format();
        QTextList *run = list;
        for (int i = 0; i < items.size(); ++i) {
            if (items[i].blockFormat().marker() != QTextBlockFormat::MarkerType::NoMarker) {
                run = nullptr;
            } else if (!run) {
                auto numbered = format;
                numbered.setStart(format.start() + i);
                run = QTextCursor(items[i]).createList(numbered);
            } else if (run != list) {
                run->add(items[i]);
            }
        }
    }
    const auto taskSpacing = qMax(gutter * 0.32, gutter - QFontMetricsF(document->defaultFont()).height());
    for (int i = 0; i < tasks.size(); ++i) {
        const auto &block = tasks[i];
        auto target = targets[i].toMap();
        target["position"] = block.position();
        targets[i] = target;
        QTextCursor cursor(block);
        cursor.deleteChar(); // The adapter's zero-width action anchor, never part of the user's label.
        auto format = block.blockFormat();
        format.setIndent(block.textList()->format().indent());
        format.setObjectIndex(-1);
        format.setMarker(QTextBlockFormat::MarkerType::NoMarker);
        format.setTopMargin(qMax(format.topMargin(), taskSpacing));
        format.setBottomMargin(qMax(format.bottomMargin(), taskSpacing));
        cursor.setBlockFormat(format);
    }
    return targets;
}

void Note::syncEditor(QObject *quickDocument, const QString &text) const
{
    const auto *quick = qobject_cast<QQuickTextDocument *>(quickDocument);
    if (!quick || !quick->textDocument()) {
        return;
    }
    auto *document = quick->textDocument();
    const auto current = document->toPlainText();
    if (current == text) {
        return;
    }

    qsizetype start = 0;
    auto oldEnd = current.size();
    auto newEnd = text.size();
    while (start < qMin(oldEnd, newEnd) && current[start] == text[start]) {
        ++start;
    }
    while (oldEnd > start && newEnd > start && current[oldEnd - 1] == text[newEnd - 1]) {
        --oldEnd;
        --newEnd;
    }
    // The editor stores UTF-16. Keep a replacement boundary outside surrogate pairs.
    if (start > 0 && current[start - 1].isHighSurrogate()) {
        --start;
    }
    if (oldEnd < current.size() && current[oldEnd].isLowSurrogate()) {
        ++oldEnd;
        ++newEnd;
    }
    QTextCursor cursor(document);
    cursor.setPosition(start);
    cursor.setPosition(oldEnd, QTextCursor::KeepAnchor);
    cursor.beginEditBlock();
    cursor.insertText(text.mid(start, newEnd - start));
    cursor.endEditBlock();
}

bool Note::activateTask(const QString &link)
{
    if (readOnly() || !link.startsWith(m_document.actionPrefix)) {
        return false;
    }
    bool valid = false;
    const auto task = link.mid(m_document.actionPrefix.size()).toInt(&valid);
    if (!valid || task < 0 || task >= m_document.markers.size()) {
        return false;
    }
    const auto marker = m_document.markers[task];
    if (marker < 0) {
        return false;
    }
    m_source[marker] = m_source[marker] == ' ' ? 'x' : ' ';
    updateDocument();
    if (!writeDraft()) {
        updateStatus(tr("Could not write a recovery draft."));
    }
    flush();
    return true;
}

bool Note::flush()
{
    m_saveTimer.stop();
    if (m_conflict) {
        return false;
    }
    if (m_source == m_saved) {
        removeDraft();
        if (!readOnly()) {
            updateStatus({});
        }
        return true;
    }

    const bool exists = QFileInfo::exists(m_path);
    const auto disk = readFile(m_path);
    if (QFileInfo(m_path).isSymLink() || exists != m_diskExisted || (exists && (!disk || *disk != m_saved))) {
        m_conflict = true;
        updateStatus(tr("The Markdown file changed on disk. Save your edits as a separate file."));
        return false;
    }
    if (!writeFile(m_path, m_source, !exists)) {
        updateStatus(tr("Could not save the Markdown file."));
        return false;
    }
    if (m_diskExisted && !m_baselineSnapshotted && !m_saved.isEmpty()) {
        recordSnapshot(m_saved, true);
        m_baselineSnapshotted = true;
    }
    m_saved = m_source;
    m_diskExisted = true;
    recordSnapshot(m_source, false);
    removeDraft();
    watchFile();
    updateStatus({});
    emit historyChanged();
    return true;
}

QString Note::diskSource() const
{
    if (QFileInfo(m_path).isSymLink()) {
        return tr("The path has become a symbolic link.");
    }
    if (const auto bytes = readFile(m_path); bytes && validUtf8(*bytes)) {
        return QString::fromUtf8(*bytes);
    }
    return QFileInfo::exists(m_path) ? tr("The file is unreadable or is invalid UTF-8.")
                                   : tr("The file no longer exists.");
}

void Note::recoverCopy()
{
    if (!m_conflict) {
        return;
    }
    const auto path = QFileInfo(m_path).absolutePath() + "/recovered-"
        + QUuid::createUuid().toString(QUuid::WithoutBraces) + ".md";
    const auto disk = readFile(m_path);
    if (QFileInfo(m_path).isSymLink() || (QFileInfo::exists(m_path) && (!disk || !validUtf8(*disk)))
        || !writeFile(path, m_source, true)) {
        updateStatus(tr("Could not resolve the conflict. Your draft is still open."));
        return;
    }
    if (!m_historyDir.isEmpty()) {
        recordSnapshot(m_source, true);
    }
    m_source = m_saved = disk.value_or(QByteArray());
    m_diskExisted = disk.has_value();
    m_baselineSnapshotted = false;
    m_conflict = false;
    removeDraft();
    updateDocument();
    emit reloaded();
    emit historyChanged();
    updateStatus(tr("Draft saved as %1").arg(QFileInfo(path).fileName()));
}
