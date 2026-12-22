#pragma once

#include <QPen>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextDocument>
#include <QTextFragment>
#include <QtMath>

inline qreal stroke_margin(QTextDocument *doc)
{
    if (!doc)
        return 4.0;
    qreal maxW = 0.0;
    for (QTextBlock blk = doc->begin(); blk.isValid(); blk = blk.next()) {
        for (auto it = blk.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid())
                continue;
            const QTextCharFormat cf = frag.charFormat();
            if (!cf.hasProperty(QTextFormat::TextOutline))
                continue;
            const QPen pen = cf.textOutline();
            if (pen.style() != Qt::NoPen)
                maxW = qMax(maxW, pen.widthF());
        }
    }
    return qMax(4.0, maxW / 2.0 + 4.0);
}

inline void update_stroke_margin(QTextDocument *doc)
{
    if (!doc)
        return;
    const qreal m = stroke_margin(doc);
    if (!qFuzzyCompare(doc->documentMargin() + 1.0, m + 1.0))
        doc->setDocumentMargin(m);
}
