#pragma once

#include <QFont>
#include <QFontMetricsF>
#include <QStringList>
#include <QTextBlock>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>

inline QFont valign_font(const QTextCharFormat &cf,
                             const QTextDocument *doc)
{
    QFont f = doc ? doc->defaultFont() : QFont();
    const qreal ps = cf.fontPointSize();
    if (ps > 0.0)
        f.setPointSizeF(ps);
    return f;
}

inline QTextCharFormat char_format_at(QTextDocument *doc, int pos)
{
    QTextCursor c(doc);
    c.setPosition(pos);
    c.setPosition(pos + 1, QTextCursor::KeepAnchor);
    return c.charFormat();
}

inline void recalc_vertical_align(QTextDocument *doc)
{
    if (!doc)
        return;
    const qreal defSize = doc->defaultFont().pointSizeF() > 0.0
                              ? doc->defaultFont().pointSizeF()
                              : 10.0;

    for (QTextBlock blk = doc->begin(); blk.isValid(); blk = blk.next()) {
        const int bp = blk.position();
        const int blen = blk.length() - 1;
        if (blen <= 0)
            continue;

        bool any = false;
        qreal domSize = -1.0;
        for (int i = bp; i < bp + blen; ++i) {
            const QTextCharFormat cf = char_format_at(doc, i);
            const QTextCharFormat::VerticalAlignment va =
                cf.verticalAlignment();
            if (va == QTextCharFormat::AlignTop ||
                va == QTextCharFormat::AlignMiddle)
                any = true;
            qreal ps = cf.fontPointSize();
            if (ps <= 0.0)
                ps = defSize;
            if (ps > domSize)
                domSize = ps;
        }
        if (!any)
            continue;

        QFont lineFont = doc->defaultFont();
        lineFont.setPointSizeF(domSize);
        const QFontMetricsF lf(lineFont);
        const qreal lineAsc = lf.ascent();
        const qreal lineH = lf.height();

        QTextCursor c(doc);
        c.beginEditBlock();
        for (int i = bp; i < bp + blen; ++i) {
            c.setPosition(i);
            c.setPosition(i + 1, QTextCursor::KeepAnchor);
            const QTextCharFormat cf = c.charFormat();
            const QTextCharFormat::VerticalAlignment va =
                cf.verticalAlignment();
            if (va != QTextCharFormat::AlignTop &&
                va != QTextCharFormat::AlignMiddle)
                continue;

            const QFontMetricsF rf(valign_font(cf, doc));
            const qreal runAsc = rf.ascent();
            const qreal runH = rf.height();
            if (runH <= 0.0)
                continue;

            qreal subida;
            if (va == QTextCharFormat::AlignTop)
                subida = lineAsc - runAsc;
            else
                subida = (lineAsc - runAsc) - (lineH - runH) / 2.0;

            const qreal pct = subida / runH * 100.0;
            if (!qFuzzyCompare(cf.baselineOffset() + 1.0, pct + 1.0)) {
                QTextCharFormat nf = cf;
                nf.setBaselineOffset(pct);
                c.setCharFormat(nf);
            }
        }
        c.endEditBlock();
    }
}
