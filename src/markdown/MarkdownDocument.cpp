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

    constexpr int options = CMARK_OPT_VALIDATE_UTF8;
    const std::unique_ptr<cmark_parser, decltype(&cmark_parser_free)> parser(
        cmark_parser_new(options), cmark_parser_free);
    for (const auto *name : {"table", "strikethrough", "autolink", "tasklist"}) {
        cmark_parser_attach_syntax_extension(parser.get(), cmark_find_syntax_extension(name));
    }
    cmark_parser_feed(parser.get(), source.constData(), source.size());
    const std::unique_ptr<cmark_node, decltype(&cmark_node_free)> root(
        cmark_parser_finish(parser.get()), cmark_node_free);

    QVector<qsizetype> lineOffsets{0};
    for (qsizetype i = 0; i < source.size(); ++i) {
        if (source[i] == '\n' || (source[i] == '\r' && (i + 1 < source.size() ? source[i + 1] : char{}) != '\n')) {
            lineOffsets.append(i + 1);
        }
    }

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

    const std::unique_ptr<char, decltype(&std::free)> rendered(
        cmark_render_html(root.get(), options, cmark_parser_get_syntax_extensions(parser.get())),
        std::free);
    const QString raw = QString::fromUtf8(rendered.get());
    // QTextDocument replaces the list marker with its native checkbox for these classes.
    static const QRegularExpression checkbox(R"(<li><input type="checkbox"[^>]*>[ \t]*(\n<p>)?)");
    auto inputs = checkbox.globalMatch(raw);
    qsizetype position = 0;
    for (qsizetype task = 0; inputs.hasNext() && task < markers.size(); ++task) {
        const auto input = inputs.next();
        html += QStringView(raw).mid(position, input.capturedStart() - position);
        html += checkedTasks[task] ? QStringLiteral("<li class=\"checked\">")
                                   : QStringLiteral("<li class=\"unchecked\">");
        html += input.captured(1);
        if (markers[task] >= 0) {
            // Mark the text block with a source action without drawing a second glyph.
            html += QStringLiteral("<a href=\"%1%2\">&#8203;</a>").arg(actionPrefix).arg(task);
        }
        position = input.capturedEnd();
    }
    html += QStringView(raw).mid(position);
}
