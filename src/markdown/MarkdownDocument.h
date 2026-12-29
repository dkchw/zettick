#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>

struct MarkdownBlock
{
    qsizetype start = 0;
    qsizetype end = 0;
    QString html;
    bool rendered = true;
};

class MarkdownDocument
{
public:
    explicit MarkdownDocument(const QByteArray &source);

    QString html;
    QString actionPrefix;
    QVector<qsizetype> markers;
    QVector<MarkdownBlock> blocks;
    int completed = 0;
};
