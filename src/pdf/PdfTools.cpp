#include "PdfTools.h"

#include <QClipboard>
#include <QDir>
#include <QFileInfo>
#include <QFutureWatcher>
#include <QGuiApplication>
#include <QJsonArray>
#include <QJsonDocument>
#include <QJsonObject>
#include <QProcess>
#include <QRegularExpression>
#include <QStandardPaths>
#include <QTemporaryDir>
#include <QtConcurrent/QtConcurrentRun>
#include <algorithm>
#include <cerrno>
#include <cmath>
#include <cstdio>
#include <fcntl.h>
#include <map>
#include <set>

struct PdfBookmark {
    QString title;
    int page;
    int depth;
    int sectionPage;
};

struct PdfOutlineNode {
    QString title;
    int page = 0;
    int sectionPage = 0;
    bool open = true;
    QJsonArray dest;
    QList<PdfOutlineNode> children;
};

struct PdfSource {
    QTemporaryDir snapshot;
    QString name;
    QString folder;
    int pages = 0;
    QList<PdfBookmark> bookmarks;
    QList<PdfOutlineNode> outline;
    QStringList levelExamples;
    QString path() const { return snapshot.filePath("source.pdf"); }
};

namespace {
struct Range {
    QString title;
    int first;
    int last;
};

struct Plan {
    QList<Range> ranges;
    QString error;
};

struct LoadResult {
    std::shared_ptr<PdfSource> source;
    QString message;
};

QString qpdf(const QStringList &arguments, QByteArray *output = nullptr)
{
    QProcess process;
    // Keep the executable path in UTF-8 so Nix records it in the runtime closure.
    process.start(QString::fromUtf8(ZETTICK_QPDF), arguments);
    if (!process.waitForStarted() || !process.waitForFinished(-1))
        return PdfTools::tr("Could not run qpdf: %1").arg(process.errorString());
    if (process.exitStatus() != QProcess::NormalExit || process.exitCode() != 0) {
        const auto error = QString::fromLocal8Bit(process.readAllStandardError()).trimmed();
        return error.isEmpty() ? PdfTools::tr("qpdf could not process this PDF.") : error.left(1000);
    }
    if (output)
        *output = process.readAllStandardOutput();
    return {};
}

int readBookmarks(const QJsonArray &items, int depth, PdfSource &source, QList<PdfOutlineNode> &tree)
{
    int firstPage = 0;
    for (const auto &value : items) {
        const auto item = value.toObject();
        const auto rawTitle = item.value("title").toString();
        const auto title = rawTitle.simplified();
        const int page = item.value("destpageposfrom1").toInt();
        const int localPage = page > 0 && page <= source.pages ? page : 0;
        const auto index = source.bookmarks.size();
        source.bookmarks.append({title.isEmpty() ? PdfTools::tr("Untitled bookmark") : title,
                                 localPage, depth, localPage});
        PdfOutlineNode node;
        node.title = rawTitle;
        node.page = localPage;
        node.open = item.value("open").toBool(true);
        node.dest = item.value("dest").toArray();
        const int childPage = readBookmarks(item.value("kids").toArray(), depth + 1, source, node.children);
        // Some PDFs use a destination-less bookmark as the heading for a chapter.
        const int sectionPage = localPage ? localPage : childPage;
        source.bookmarks[index].sectionPage = sectionPage;
        node.sectionPage = sectionPage;
        tree.append(std::move(node));
        if (sectionPage && (!firstPage || sectionPage < firstPage))
            firstPage = sectionPage;
    }
    return firstPage;
}

struct FilteredBookmark {
    QString title;
    int page = 0;
    bool open = true;
    QJsonArray dest;
    QList<FilteredBookmark> children;
};

QList<FilteredBookmark> filterOutline(const QList<PdfOutlineNode> &nodes, int first, int last)
{
    QList<FilteredBookmark> result;
    for (const auto &node : nodes) {
        auto children = filterOutline(node.children, first, last);
        const bool pageInRange = node.page >= first && node.page <= last;
        const bool unlinkedStartInRange = node.page == 0 && node.sectionPage >= first
            && node.sectionPage <= last && !children.isEmpty();
        if (pageInRange || unlinkedStartInRange) {
            FilteredBookmark kept;
            kept.title = node.title;
            kept.page = pageInRange ? node.page - first + 1 : 0;
            kept.open = node.open;
            if (pageInRange)
                kept.dest = node.dest;
            kept.children = std::move(children);
            result.append(std::move(kept));
        } else {
            // Drop out-of-range ancestors so in-range descendants stay accessible without dead links.
            for (auto &child : children)
                result.append(std::move(child));
        }
    }
    return result;
}

QJsonArray remapDest(const QJsonArray &original, const QString &pageRef)
{
    if (original.size() >= 2 && original.at(1).isString()) {
        const auto mode = original.at(1).toString();
        int expectedParams = -1;
        if (mode == "/Fit" || mode == "/FitB")
            expectedParams = 0;
        else if (mode == "/FitH" || mode == "/FitV" || mode == "/FitBH" || mode == "/FitBV")
            expectedParams = 1;
        else if (mode == "/XYZ")
            expectedParams = 3;
        else if (mode == "/FitR")
            expectedParams = 4;
        if (expectedParams >= 0 && original.size() == expectedParams + 2) {
            QJsonArray dest;
            dest.append(pageRef);
            dest.append(mode);
            bool valid = true;
            for (int i = 2; i < original.size(); ++i) {
                const auto value = original.at(i);
                const bool ok = (value.isDouble() && std::isfinite(value.toDouble()))
                    || (value.isNull() && mode != "/FitR");
                if (!ok) {
                    valid = false;
                    break;
                }
                dest.append(value);
            }
            if (valid)
                return dest;
        }
    }
    return {pageRef, QStringLiteral("/Fit")};
}

int visibleOutlineCount(const QList<FilteredBookmark> &nodes)
{
    int count = 0;
    for (const auto &node : nodes) {
        ++count;
        if (node.open && !node.children.isEmpty())
            count += visibleOutlineCount(node.children);
    }
    return count;
}

void writeOutlineLevel(const QList<FilteredBookmark> &nodes, const QString &parentRef,
                       const QStringList &pageObjects, qint64 &nextId, QJsonObject &objects,
                       QString &firstRef, QString &lastRef)
{
    QStringList refs;
    refs.reserve(nodes.size());
    for (qsizetype i = 0; i < nodes.size(); ++i)
        refs.append(QStringLiteral("%1 0 R").arg(nextId++));
    firstRef = refs.first();
    lastRef = refs.last();
    for (qsizetype i = 0; i < nodes.size(); ++i) {
        const auto &node = nodes[i];
        QJsonObject dict;
        dict.insert(QStringLiteral("/Title"), QStringLiteral("u:") + node.title);
        dict.insert(QStringLiteral("/Parent"), parentRef);
        if (i > 0)
            dict.insert(QStringLiteral("/Prev"), refs[i - 1]);
        if (i + 1 < nodes.size())
            dict.insert(QStringLiteral("/Next"), refs[i + 1]);
        if (node.page > 0 && node.page <= pageObjects.size())
            dict.insert(QStringLiteral("/Dest"), remapDest(node.dest, pageObjects[node.page - 1]));
        if (!node.children.isEmpty()) {
            QString childFirst;
            QString childLast;
            writeOutlineLevel(node.children, refs[i], pageObjects, nextId, objects, childFirst, childLast);
            dict.insert(QStringLiteral("/First"), childFirst);
            dict.insert(QStringLiteral("/Last"), childLast);
            const int descCount = visibleOutlineCount(node.children);
            dict.insert(QStringLiteral("/Count"), node.open ? descCount : -descCount);
        }
        objects.insert(QStringLiteral("obj:") + refs[i], QJsonObject{{QStringLiteral("value"), dict}});
    }
}

QString applyBookmarks(const QString &rawPdf, const QString &outputPdf,
                       const QList<FilteredBookmark> &bookmarks, int expectedPages, QTemporaryDir &work)
{
    QByteArray output;
    auto error = qpdf({"--json", "--json-key=pages", "--json-key=qpdf", "--json-object=trailer", rawPdf}, &output);
    if (!error.isEmpty())
        return error;
    const auto info = QJsonDocument::fromJson(output).object();
    const auto pages = info.value("pages").toArray();
    const auto qpdfArray = info.value("qpdf").toArray();
    if (pages.size() != expectedPages || qpdfArray.size() < 2)
        return PdfTools::tr("Could not read the exported PDF structure.");
    QStringList pageObjects;
    pageObjects.reserve(pages.size());
    for (const auto &page : pages) {
        const auto ref = page.toObject().value("object").toString();
        if (ref.isEmpty())
            return PdfTools::tr("Could not read the exported PDF page references.");
        pageObjects.append(ref);
    }
    const qint64 maxId = qpdfArray.at(0).toObject().value("maxobjectid").toInteger();
    const auto rootRef = qpdfArray.at(1).toObject().value("trailer").toObject()
        .value("value").toObject().value("/Root").toString();
    if (maxId < 1 || rootRef.isEmpty())
        return PdfTools::tr("Could not read the exported PDF catalog.");

    error = qpdf({"--json", "--json-key=qpdf", "--json-object=" + rootRef, rawPdf}, &output);
    if (!error.isEmpty())
        return error;
    const auto rootArray = QJsonDocument::fromJson(output).object().value("qpdf").toArray();
    if (rootArray.size() < 2)
        return PdfTools::tr("Could not read the exported PDF catalog.");
    auto rootDict = rootArray.at(1).toObject().value("obj:" + rootRef).toObject().value("value").toObject();
    if (rootDict.isEmpty())
        return PdfTools::tr("Could not read the exported PDF catalog.");

    qint64 nextId = maxId + 1;
    const auto outlinesRef = QStringLiteral("%1 0 R").arg(nextId++);
    QJsonObject updateObjects;
    QString firstRef;
    QString lastRef;
    writeOutlineLevel(bookmarks, outlinesRef, pageObjects, nextId, updateObjects, firstRef, lastRef);
    updateObjects.insert(QStringLiteral("obj:") + outlinesRef, QJsonObject{{QStringLiteral("value"), QJsonObject{
        {QStringLiteral("/Type"), QStringLiteral("/Outlines")},
        {QStringLiteral("/First"), firstRef},
        {QStringLiteral("/Last"), lastRef},
        {QStringLiteral("/Count"), visibleOutlineCount(bookmarks)},
    }}});
    rootDict.insert(QStringLiteral("/Outlines"), outlinesRef);
    updateObjects.insert(QStringLiteral("obj:") + rootRef, QJsonObject{{QStringLiteral("value"), rootDict}});

    const QJsonObject update{
        {QStringLiteral("qpdf"), QJsonArray{
            QJsonObject{{QStringLiteral("jsonversion"), 2}},
            updateObjects,
        }},
    };
    const auto jsonData = QJsonDocument(update).toJson(QJsonDocument::Compact);
    const auto jsonPath = work.filePath("bookmarks.json");
    QFile jsonFile(jsonPath);
    if (!jsonFile.open(QIODevice::WriteOnly | QIODevice::Truncate)
        || jsonFile.write(jsonData) != jsonData.size() || !jsonFile.flush())
        return PdfTools::tr("Could not write temporary bookmark data.");
    jsonFile.close();
    return qpdf({rawPdf, QStringLiteral("--update-from-json=") + jsonPath, outputPdf});
}

LoadResult loadPdf(const QString &path)
{
    auto source = std::make_shared<PdfSource>();
    const QFileInfo file(path);
    if (!file.isFile() || !source->snapshot.isValid() || !QFile::copy(path, source->path()))
        return {{}, PdfTools::tr("Could not read the PDF into a private temporary file.")};
    source->name = file.fileName();
    source->folder = file.absolutePath();
    QByteArray output;
    auto error = qpdf({"--show-npages", source->path()}, &output);
    if (!error.isEmpty())
        return {{}, error};
    source->pages = output.trimmed().toInt();
    if (source->pages < 1)
        return {{}, PdfTools::tr("This PDF contains no pages.")};
    error = qpdf({"--json", "--json-key=outlines", source->path()}, &output);
    if (!error.isEmpty())
        return {{}, error};
    const auto outlines = QJsonDocument::fromJson(output).object().value("outlines");
    if (!outlines.isArray())
        return {{}, PdfTools::tr("Could not read the bookmark tree.")};
    readBookmarks(outlines.toArray(), 0, *source, source->outline);
    for (const auto &mark : source->bookmarks) {
        if (mark.sectionPage && mark.depth == source->levelExamples.size())
            source->levelExamples.append(mark.title);
    }
    return {source, {}};
}

Plan makePlan(const PdfSource &source, int boundary, const QString &cuts, bool individual, int maxLevel)
{
    std::map<int, QString> starts;
    if (boundary == PdfTools::Bookmark) {
        if (!individual && (maxLevel < 0 || maxLevel > source.levelExamples.size()))
            return {{}, PdfTools::tr("Choose a bookmark level from this PDF.")};
        const bool limitDepth = !individual && maxLevel > 0 && maxLevel < source.levelExamples.size();
        for (const auto &mark : source.bookmarks) {
            if (limitDepth && mark.depth >= maxLevel)
                continue;
            const int page = (individual || limitDepth) ? mark.sectionPage : mark.page;
            if (page)
                starts.try_emplace(page, mark.title);
        }
        if (starts.empty())
            return {{}, PdfTools::tr("This PDF has no bookmarks pointing to local pages. Choose a manual cut.")};
        const bool frontMatter = starts.begin()->first > 1;
        if (frontMatter)
            starts.emplace(1, PdfTools::tr("Front matter"));
        if (individual) {
            // A parent section includes its descendants up to the next peer or ancestor.
            Plan result;
            if (frontMatter)
                result.ranges.append({starts.begin()->second, 1, std::next(starts.begin())->first - 1});
            std::map<int, QList<int>> byDepth;
            for (const auto &mark : source.bookmarks) {
                if (!mark.sectionPage)
                    continue;
                byDepth[mark.depth].append(result.ranges.size());
                result.ranges.append({QString(mark.depth * 2, ' ') + mark.title, mark.sectionPage, source.pages});
            }
            std::set<int> boundaries;
            for (const auto &[depth, indexes] : byDepth) {
                for (const int index : indexes)
                    boundaries.insert(result.ranges[index].first);
                for (const int index : indexes) {
                    const auto next = boundaries.upper_bound(result.ranges[index].first);
                    if (next != boundaries.end())
                        result.ranges[index].last = *next - 1;
                }
            }
            return result;
        }
    } else if (boundary == PdfTools::LastPage || boundary == PdfTools::FirstPage) {
        const int minimum = boundary == PdfTools::LastPage ? 1 : 2;
        const int maximum = boundary == PdfTools::LastPage ? source.pages - 1 : source.pages;
        if (minimum > maximum)
            return {{}, PdfTools::tr("A manual cut requires at least two pages.")};
        starts.emplace(1, QString());
        for (const auto &token : cuts.split(',')) {
            bool ok;
            const int page = token.trimmed().toInt(&ok);
            if (!ok || page < minimum || page > maximum)
                return {{}, PdfTools::tr("Enter cut pages from %1 to %2, separated by commas.").arg(minimum).arg(maximum)};
            starts.emplace(boundary == PdfTools::LastPage ? page + 1 : page, QString());
        }
    } else {
        return {{}, PdfTools::tr("Choose a cut method.")};
    }
    Plan result;
    for (auto it = starts.begin(); it != starts.end(); ++it) {
        const auto next = std::next(it);
        const int last = next == starts.end() ? source.pages : next->first - 1;
        const auto title = it->second.isEmpty() ? PdfTools::tr("Part %1").arg(result.ranges.size() + 1) : it->second;
        result.ranges.append({title, it->first, last});
    }
    return result;
}

QString filenamePart(QString text)
{
    static const QRegularExpression unsafe(QStringLiteral("[^\\p{L}\\p{N} _-]+"));
    text = text.simplified().replace(unsafe, "-").left(80);
    // Leave room for the range and collision suffix under Linux NAME_MAX.
    while (text.toUtf8().size() > 80)
        text.chop(1);
    return text.isEmpty() ? QStringLiteral("PDF") : text;
}

QString exportRanges(const PdfSource &source, const QString &folder, const QList<Range> &ranges, bool singleFile)
{
    if (!QDir().mkpath(folder))
        return PdfTools::tr("Could not create the output folder.");
    QTemporaryDir staging(QDir(folder).filePath(".zettick-XXXXXX"));
    if (!staging.isValid())
        return PdfTools::tr("Could not create temporary files in the output folder.");
    const auto stem = filenamePart(QFileInfo(source.name).completeBaseName());
    QString file;
    for (const auto &range : ranges) {
        const auto baseName = QString("%1_%2-%3_%4").arg(stem).arg(range.first, 4, 10, QChar('0'))
            .arg(range.last, 4, 10, QChar('0')).arg(filenamePart(range.title));
        file = baseName + ".pdf";
        for (int i = 2; QFileInfo::exists(staging.filePath(file)); ++i)
            file = QString("%1 (%2).pdf").arg(baseName).arg(i);
        const auto bookmarks = filterOutline(source.outline, range.first, range.last);
        const auto destination = staging.filePath(file);
        QString error;
        if (bookmarks.isEmpty()) {
            error = qpdf({"--empty", "--pages", source.path(),
                QString("%1-%2").arg(range.first).arg(range.last), "--", destination});
        } else {
            QTemporaryDir work;
            if (!work.isValid())
                return PdfTools::tr("Could not create temporary files for bookmark export.");
            const auto rawPdf = work.filePath("raw.pdf");
            error = qpdf({"--empty", "--pages", source.path(),
                QString("%1-%2").arg(range.first).arg(range.last), "--", rawPdf});
            if (error.isEmpty())
                error = applyBookmarks(rawPdf, destination, bookmarks, range.last - range.first + 1, work);
        }
        if (!error.isEmpty())
            return PdfTools::tr("Export failed. %1").arg(error);
    }
    const auto base = singleFile ? QFileInfo(file).completeBaseName() : stem + "-sections";
    const auto from = QFile::encodeName(singleFile ? staging.filePath(file) : staging.path());
    for (int i = 1; ; ++i) {
        const QString suffix = i == 1 ? QString() : QString(" (%1)").arg(i);
        const auto destination = QDir(folder).filePath(base + suffix + (singleFile ? ".pdf" : ""));
        if (::renameat2(AT_FDCWD, from.constData(), AT_FDCWD, QFile::encodeName(destination).constData(), RENAME_NOREPLACE) == 0) {
            if (!singleFile)
                staging.setAutoRemove(false);
            return PdfTools::tr("Saved to %1").arg(destination);
        }
        if (errno != EEXIST)
            return PdfTools::tr("Could not publish the exported PDF files in %1.").arg(folder);
    }
}
}

QString PdfTools::fileName() const { return m_source ? m_source->name : QString(); }
QUrl PdfTools::sourceFolder() const
{
    return m_source && !m_source->folder.isEmpty() ? QUrl::fromLocalFile(m_source->folder) : QUrl();
}
QString PdfTools::sectionFolderPath() const
{
    if (!m_source || m_source->folder.isEmpty())
        return {};
    const auto stem = filenamePart(QFileInfo(m_source->name).completeBaseName());
    return QDir(m_source->folder).filePath(stem + QStringLiteral("-sections"));
}
int PdfTools::pages() const { return m_source ? m_source->pages : 0; }
QStringList PdfTools::bookmarkLevels() const
{
    QStringList choices{tr("All levels")};
    if (m_source) {
        // The deepest level already has the same cuts as “All levels”.
        for (int i = 0; i + 1 < m_source->levelExamples.size(); ++i)
            choices.append(tr("Through level %1 · %2").arg(i + 1).arg(m_source->levelExamples[i]));
    }
    return choices;
}

QUrl PdfTools::desktop() const
{
    const auto desktop = qEnvironmentVariable("ZETTICK_EXPORT_DESKTOP");
    if (qEnvironmentVariableIsSet("ZETTICK_LOCAL_PROFILE") && QDir::isAbsolutePath(desktop))
        return QUrl::fromLocalFile(desktop);
    return QUrl::fromLocalFile(QStandardPaths::writableLocation(QStandardPaths::DesktopLocation));
}

void PdfTools::load(const QUrl &file)
{
    if (m_busy)
        return;
    if (!file.isLocalFile() || !file.host().isEmpty() || !QFileInfo(file.toLocalFile()).isFile()) {
        m_source.reset();
        m_message = tr("Choose a local PDF file.");
        emit changed();
        emit loaded();
        return;
    }
    m_busy = true;
    m_message = tr("Reading PDF…");
    emit changed();
    auto *watcher = new QFutureWatcher<LoadResult>(this);
    connect(watcher, &QFutureWatcher<LoadResult>::finished, this, [this, watcher] {
        const auto result = watcher->result();
        watcher->deleteLater();
        m_source = result.source;
        m_busy = false;
        m_message = result.message;
        emit changed();
        emit loaded();
    });
    watcher->setFuture(QtConcurrent::run(loadPdf, file.toLocalFile()));
}

void PdfTools::clear()
{
    if (m_busy || (!m_source && m_message.isEmpty()))
        return;
    m_source.reset();
    m_message.clear();
    emit changed();
    emit loaded();
}

QString PdfTools::markdown(bool pageNumbers) const
{
    QStringList lines;
    if (m_source) {
        static const QRegularExpression numberedList(QStringLiteral(R"(^[0-9]{1,9}\.(?:\s|$))"));
        for (const auto &mark : m_source->bookmarks) {
            QString title;
            const auto orderedPrefix = numberedList.match(mark.title);
            const int listDot = orderedPrefix.hasMatch() ? mark.title.indexOf('.') : -1;
            for (qsizetype i = 0; i < mark.title.size(); ++i) {
                const auto ch = mark.title.at(i);
                if (QStringView(u"\\`*_{}[]()<>#!|~&").contains(ch) || i == listDot
                    || (i == 0 && (ch == '-' || ch == '+')))
                    title += QLatin1Char('\\');
                title += ch;
            }
            auto line = QString(mark.depth * 4, ' ') + "- " + title;
            if (pageNumbers && mark.page)
                line += tr(" (p. %1)").arg(mark.page);
            lines.append(line);
        }
    }
    return lines.join('\n');
}

void PdfTools::copyOutline(bool pageNumbers) const
{
    const auto text = markdown(pageNumbers);
    if (!text.isEmpty())
        QGuiApplication::clipboard()->setText(text);
}

QVariantMap PdfTools::plan(int boundary, const QString &cuts, bool individual, int maxLevel) const
{
    QVariantList rows;
    Plan plan;
    if (m_source)
        plan = makePlan(*m_source, boundary, cuts, individual, maxLevel);
    for (const auto &range : plan.ranges) {
        rows.append(QVariantMap{{"title", range.title}, {"first", range.first}, {"last", range.last},
            {"label", tr("%1  ·  %2–%3").arg(range.title, QString::number(range.first), QString::number(range.last))}});
    }
    return {{"ranges", rows}, {"error", plan.error}};
}

void PdfTools::exportPdf(const QUrl &folder, int boundary, const QString &cuts, bool individual,
                         const QList<int> &selection, int maxLevel, bool alwaysCreateFolder)
{
    if (m_busy || !m_source)
        return;
    const auto plan = makePlan(*m_source, boundary, cuts, individual, maxLevel);
    if (!folder.isLocalFile() || !folder.host().isEmpty() || !QDir::isAbsolutePath(folder.toLocalFile())
        || !plan.error.isEmpty()) {
        m_message = plan.error.isEmpty() ? tr("Choose a local output folder.") : plan.error;
        emit changed();
        return;
    }
    QList<Range> ranges;
    if (individual) {
        const std::set<int> indexes(selection.begin(), selection.end());
        if (indexes.empty() || *indexes.begin() < 0 || *indexes.rbegin() >= plan.ranges.size()) {
            m_message = tr("Select one or more sections from the current preview.");
            emit changed();
            return;
        }
        for (int index : indexes)
            ranges.append(plan.ranges[index]);
    } else {
        ranges = plan.ranges;
    }
    const bool singleFile = !alwaysCreateFolder && individual && ranges.size() == 1;
    m_busy = true;
    m_message = tr("Exporting PDF…");
    emit changed();
    auto *watcher = new QFutureWatcher<QString>(this);
    connect(watcher, &QFutureWatcher<QString>::finished, this, [this, watcher] {
        m_message = watcher->result();
        watcher->deleteLater();
        m_busy = false;
        emit changed();
    });
    watcher->setFuture(QtConcurrent::run([source = m_source, path = folder.toLocalFile(),
        ranges = std::move(ranges), singleFile] {
        return exportRanges(*source, path, ranges, singleFile);
    }));
}
