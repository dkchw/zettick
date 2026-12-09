#pragma once

#include <QByteArray>
#include <QString>
#include <QVector>

class MarkdownDocument
{
public:
    explicit MarkdownDocument(const QByteArray &source);

    QString html;
    QString actionPrefix;
    QVector<qsizetype> markers;
    int completed = 0;
};
