#include "MarkdownDocument.h"

#include <QRegularExpression>
#include <QUuid>
#include <cmark-gfm.h>
#include <cmark-gfm-core-extensions.h>
#include <cstdlib>
#include <memory>

MarkdownDocument::MarkdownDocument(const QByteArray &source)
    : actionPrefix("zettick-task:" + QUuid::createUuid().toString(QUuid::WithoutBraces) + "/")
{
    static const bool registered = [] {
        cmark_gfm_core_extensions_ensure_registered();
        return true;
    }();
    Q_UNUSED(registered);

    const qsizetype bomOffset = source.startsWith("\xEF\xBB\xBF") ? 3 : 0;
    constexpr int options = CMARK_OPT_VALIDATE_UTF8;
    const std::unique_ptr<cmark_parser, decltype(&cmark_parser_free)> parser(
        cmark_parser_new(options), cmark_parser_free);
    for (const auto *name : {"table", "strikethrough", "autolink", "tasklist"}) {
        cmark_parser_attach_syntax_extension(parser.get(), cmark_find_syntax_extension(name));
    }
    cmark_parser_feed(parser.get(), source.constData() + bomOffset, source.size() - bomOffset);
    const std::unique_ptr<cmark_node, decltype(&cmark_node_free)> root(
        cmark_parser_finish(parser.get()), cmark_node_free);

    QVector<qsizetype> lineOffsets{bomOffset};
    for (qsizetype i = bomOffset; i < source.size(); ++i) {
        if (source[i] == '\n' || (source[i] == '\r' && (i + 1 < source.size() ? source[i + 1] : char{}) != '\n')) {
            lineOffsets.append(i + 1);
        }
    }
    auto lineEnd = [&](int line) -> qsizetype {
        if (line <= 0 || line > lineOffsets.size()) {
            return source.size();
        }
        qsizetype end = line < lineOffsets.size() ? lineOffsets[line] : source.size();
        if (end > lineOffsets[line - 1] && source[end - 1] == '\n') {
            --end;
        }
        if (end > lineOffsets[line - 1] && source[end - 1] == '\r') {
            --end;
        }
        return end;
    };

    static const QRegularExpression markerPattern(R"(^([*+-]|[0-9]{1,9}[.)])[ \t]+\[([ xX])\])");
    const std::unique_ptr<cmark_iter, decltype(&cmark_iter_free)> iterator(
        cmark_iter_new(root.get()), cmark_iter_free);
    QVector<bool> checkedTasks;
    QVector<cmark_node *> images;
    for (auto event = cmark_iter_next(iterator.get()); event != CMARK_EVENT_DONE;
         event = cmark_iter_next(iterator.get())) {
        if (event != CMARK_EVENT_ENTER) {
            continue;
        }
        auto *node = cmark_iter_get_node(iterator.get());
        if (cmark_node_get_type(node) == CMARK_NODE_IMAGE) {
            images.append(node);
        }
        if (QByteArrayView(cmark_node_get_type_string(node)) != "tasklist") {
            continue;
        }

        const int line = cmark_node_get_start_line(node) - 1;
        const int column = cmark_node_get_start_column(node) - 1;
        const bool checked = cmark_gfm_extensions_get_tasklist_item_checked(node);
        qsizetype marker = -1;
        if (line >= 0 && line < lineOffsets.size() && column >= 0) {
            const auto offset = lineOffsets[line] + column;
            const auto end = line + 1 < lineOffsets.size() ? lineOffsets[line + 1] : source.size();
            if (offset < end) {
                // The marker prefix contains ASCII bytes, so capture offsets also index the source.
                const auto match = markerPattern.match(QString::fromLatin1(source.constData() + offset, end - offset));
                if (match.hasMatch() && (match.captured(2) != " ") == checked) {
                    marker = offset + match.capturedStart(2);
                }
            }
        }
        markers.append(marker);
        checkedTasks.append(checked);
        completed += checked;
    }

    // Qt rich text can load image resources. Replace images with their alternative text first.
    // Replace children before parents so nested image nodes stay valid.
    for (auto it = images.crbegin(); it != images.crend(); ++it) {
        auto *image = *it;
        QByteArray alt;
        const std::unique_ptr<cmark_iter, decltype(&cmark_iter_free)> children(
            cmark_iter_new(image), cmark_iter_free);
        for (auto event = cmark_iter_next(children.get()); event != CMARK_EVENT_DONE;
             event = cmark_iter_next(children.get())) {
            if (event == CMARK_EVENT_ENTER) {
                if (const auto *literal = cmark_node_get_literal(cmark_iter_get_node(children.get()))) {
                    alt += literal;
                }
            }
        }
        auto *replacement = cmark_node_new(CMARK_NODE_TEXT);
        cmark_node_set_literal(replacement, alt.constData());
        cmark_node_replace(image, replacement);
        cmark_node_free(image);
    }

    auto *extensions = cmark_parser_get_syntax_extensions(parser.get());
    static const QRegularExpression checkbox(R"(<li><input type="checkbox"[^>]*>[ \t]*(\n<p>)?)");
    auto rewriteCheckboxes = [&](const QString &raw, qsizetype &task) {
        QString out;
        auto inputs = checkbox.globalMatch(raw);
        qsizetype position = 0;
        while (inputs.hasNext() && task < markers.size()) {
            const auto input = inputs.next();
            out += QStringView(raw).mid(position, input.capturedStart() - position);
            out += checkedTasks[task] ? QStringLiteral("<li class=\"checked\">")
                                      : QStringLiteral("<li class=\"unchecked\">");
            out += input.captured(1);
            if (markers[task] >= 0) {
                // Mark the text block with a source action without drawing a second glyph.
                out += QStringLiteral("<a href=\"%1%2\">&#8203;</a>").arg(actionPrefix).arg(task);
            }
            position = input.capturedEnd();
            ++task;
        }
        out += QStringView(raw).mid(position);
        return out;
    };

    const std::unique_ptr<char, decltype(&std::free)> rendered(
        cmark_render_html(root.get(), options, extensions), std::free);
    qsizetype docTask = 0;
    // QTextDocument replaces the list marker with its native checkbox for these classes.
    html = rewriteCheckboxes(QString::fromUtf8(rendered.get()), docTask);

    auto appendGapBlock = [&](qsizetype from, qsizetype to) {
        while (from < to && (source[from] == '\r' || source[from] == '\n' || source[from] == ' ' || source[from] == '\t')) {
            ++from;
        }
        while (to > from && (source[to - 1] == '\r' || source[to - 1] == '\n' || source[to - 1] == ' ' || source[to - 1] == '\t')) {
            --to;
        }
        if (from >= to) {
            return;
        }
        const auto text = QString::fromUtf8(source.constData() + from, to - from);
        blocks.append({from, to, QStringLiteral("<pre>%1</pre>").arg(text.toHtmlEscaped()), false});
    };

    qsizetype cursor = bomOffset;
    qsizetype blockTask = 0;
    for (auto *child = cmark_node_first_child(root.get()); child; child = cmark_node_next(child)) {
        const int startLine = cmark_node_get_start_line(child);
        const int endLine = cmark_node_get_end_line(child);
        if (startLine <= 0 || startLine > lineOffsets.size() || endLine < startLine || endLine > lineOffsets.size()) {
            continue;
        }
        qsizetype start = lineOffsets[startLine - 1];
        const qsizetype end = lineEnd(endLine);
        if (start < cursor) {
            start = cursor;
        }
        if (end < start) {
            continue;
        }
        appendGapBlock(cursor, start);
        if (cmark_node_get_type(child) == CMARK_NODE_HTML_BLOCK) {
            const auto rawBlock = QString::fromUtf8(source.constData() + start, end - start);
            blocks.append({start, end, QStringLiteral("<pre>%1</pre>").arg(rawBlock.toHtmlEscaped()), false});
        } else {
            const std::unique_ptr<char, decltype(&std::free)> chunk(
                cmark_render_html(child, options, extensions), std::free);
            blocks.append({start, end, rewriteCheckboxes(QString::fromUtf8(chunk.get()), blockTask), true});
        }
        cursor = end;
    }
    appendGapBlock(cursor, source.size());
}
