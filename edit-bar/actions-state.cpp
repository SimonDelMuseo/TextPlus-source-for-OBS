#include "edit-bar.hpp"
#include "special-chars-dialog.hpp"
#include "vertical-align-recalc.hpp"
#include "stroke-margin.hpp"

#include <obs-module.h>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QColorDialog>
#include <QConicalGradient>
#include <QCoreApplication>
#include <QDate>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QEvent>
#include <QKeyEvent>
#include <QFile>
#include <QFontDialog>
#include <QFontInfo>
#include <QFontMetrics>
#include <QFrame>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QIcon>
#include <QKeySequence>
#include <QLabel>
#include <QLocale>
#include <QLayout>
#include <QLayoutItem>
#include <QLineEdit>
#include <QLinearGradient>
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QPolygonF>
#include <QPointer>
#include <QPushButton>
#include <QRadialGradient>
#include <QResizeEvent>
#include <QSignalBlocker>
#include <QVBoxLayout>
#include <QShortcut>
#include <QStyleOptionButton>
#include <QStyleOptionMenuItem>
#include <QStylePainter>
#include <QSvgRenderer>
#include <QTextBlock>
#include <QTextBlockFormat>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextDocument>
#include <QTextEdit>
#include <QTextFormat>
#include <QTextFragment>
#include <QTextLayout>
#include <QTextList>
#include <QTextListFormat>
#include <QTextTable>
#include <QTime>
#include <QValidator>
#include <QVector>
#include <QWidgetAction>
#include <cmath>
#include <functional>
#include <memory>

void TextEditActions::applyFontSize(int pt)
{
    if (!m_editor)
        return;
    QTextCharFormat f;
    f.setFontPointSize(qBound(1, pt, 999));
    m_editor->mergeCurrentCharFormat(f);
    refresh();
}

int TextEditActions::currentFontSize() const
{
    if (!m_editor)
        return 10;
    qreal ps = m_editor->textCursor().charFormat().fontPointSize();
    if (ps <= 0.0)
        ps = m_editor->currentFont().pointSizeF();
    if (ps <= 0.0)
        ps = QFontInfo(m_editor->currentFont()).pointSizeF();
    if (ps <= 0.0)
        ps = 10.0;
    return qBound(1, qRound(ps), 999);
}

void TextEditActions::applyLineSpacing(double mult)
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    const int pct = qRound(mult * 100.0);
    QTextDocument *doc = m_editor->document();
    QTextCursor c = m_editor->textCursor();
    const bool sel = c.hasSelection();
    const int start = c.selectionStart();
    const int end = c.selectionEnd();

    QVector<QTextBlock> blocks;
    for (QTextBlock b = doc->findBlock(start);
         b.isValid() && b.position() <= end; b = b.next())
        blocks.append(b);

    c.beginEditBlock();
    for (int i = blocks.size() - 1; i >= 0; --i) {
        const QTextBlock b = blocks[i];
        const int bp = b.position();
        const int bs = qMax(start, bp);
        const int be = qMin(end, bp + b.length() - 1);
        if (sel && be <= bs)
            continue;

        QTextLayout *lay = static_cast<QTextLayout *>(b.layout());
        const int n = lay ? lay->lineCount() : 0;
        int first = 0;
        int last = 0;
        if (n > 1) {
            auto lineAt = [lay, n](int off) {
                int k = 0;
                for (int li = 0; li < n; ++li) {
                    if (lay->lineAt(li).textStart() <= off)
                        k = li;
                    else
                        break;
                }
                return k;
            };
            first = lineAt(bs - bp);
            last = lineAt(sel ? (be - 1 - bp) : (bs - bp));
        }

        int cutTail = -1;
        int cutHead = -1;
        if (n > 1 && !b.textList()) {
            if (last < n - 1)
                cutTail = bp + lay->lineAt(last + 1).textStart();
            if (first > 0)
                cutHead = bp + lay->lineAt(first).textStart();
        }

        if (cutTail >= 0) {
            QTextCursor bc(doc);
            bc.setPosition(cutTail);
            bc.insertBlock();
            QTextCursor fc(doc);
            fc.setPosition(cutTail);
            fc.setBlockFormat(b.blockFormat());
        }
        if (cutHead >= 0) {
            QTextCursor bc(doc);
            bc.setPosition(cutHead);
            bc.insertBlock();
        }
        QTextBlock target = doc->findBlock(cutHead >= 0 ? cutHead : bp);
        QTextBlockFormat bf = b.blockFormat();
        bf.setLineHeight(pct, QTextBlockFormat::ProportionalHeight);
        QTextCursor fc(target);
        fc.setBlockFormat(bf);
    }
    c.endEditBlock();
    refresh();
}

double TextEditActions::currentLineSpacing() const
{
    if (!m_editor)
        return 0.0;
    const QTextBlockFormat bf =
        m_editor->textCursor().block().blockFormat();
    if (bf.lineHeightType() != QTextBlockFormat::ProportionalHeight)
        return 0.0;
    const qreal lh = bf.lineHeight();
    return (lh <= 0.0 ? 100.0 : lh) / 100.0;
}

void TextEditActions::applyVerticalAlign(int mode)
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    QTextCharFormat f;
    if (mode == 0)
        f.setVerticalAlignment(QTextCharFormat::AlignTop);
    else if (mode == 1)
        f.setVerticalAlignment(QTextCharFormat::AlignMiddle);
    else {
        f.setVerticalAlignment(QTextCharFormat::AlignNormal);
        f.setBaselineOffset(0.0);
    }
    QTextCursor cur = m_editor->textCursor();
    cur.beginEditBlock();
    m_editor->mergeCurrentCharFormat(f);
    if (mode != 2)
        recalc_vertical_align(m_editor->document());
    cur.endEditBlock();
    refresh();
}

void TextEditActions::applyWordSpacing(qreal px)
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    QTextCharFormat f;
    f.setFontWordSpacing(px);
    m_editor->mergeCurrentCharFormat(f);
    refresh();
}

qreal TextEditActions::currentWordSpacing() const
{
    if (!m_editor)
        return 0.0;
    return m_editor->textCursor().charFormat().fontWordSpacing();
}

void TextEditActions::applyLetterSpacing(qreal px)
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    QTextCharFormat f;
    f.setFontLetterSpacingType(QFont::AbsoluteSpacing);
    f.setFontLetterSpacing(px);

    const QTextCursor sel = m_editor->textCursor();
    if (!sel.hasSelection()) {
        m_editor->mergeCurrentCharFormat(f);
        refresh();
        return;
    }
    const int s = sel.selectionStart();
    const int e = sel.selectionEnd();
    if (px != 0.0 && e - s < 2)
        return;

    QTextCursor edit(m_editor->document());
    edit.beginEditBlock();
    if (px == 0.0) {
        edit.setPosition(s);
        edit.setPosition(e, QTextCursor::KeepAnchor);
        edit.mergeCharFormat(f);
    } else {
        edit.setPosition(s);
        edit.setPosition(e - 1, QTextCursor::KeepAnchor);
        edit.mergeCharFormat(f);
        QTextCursor r(m_editor->document());
        r.setPosition(e - 1);
        r.setPosition(e, QTextCursor::KeepAnchor);
        const QTextCharFormat lf = r.charFormat();
        if (lf.fontLetterSpacingType() == QFont::AbsoluteSpacing &&
            lf.fontLetterSpacing() != 0.0) {
            QTextCharFormat clear;
            clear.setFontLetterSpacingType(QFont::AbsoluteSpacing);
            clear.setFontLetterSpacing(0.0);
            edit.setPosition(e - 1);
            edit.setPosition(e, QTextCursor::KeepAnchor);
            edit.mergeCharFormat(clear);
        }
    }
    edit.endEditBlock();
    refresh();
}

qreal TextEditActions::currentLetterSpacing() const
{
    if (!m_editor)
        return 0.0;
    QTextCursor c = m_editor->textCursor();
    if (c.hasSelection()) {
        const int s = c.selectionStart();
        c.setPosition(s);
        c.setPosition(s + 1, QTextCursor::KeepAnchor);
    }
    const QTextCharFormat cf = c.charFormat();
    if (cf.fontLetterSpacingType() != QFont::AbsoluteSpacing)
        return 0.0;
    return cf.fontLetterSpacing();
}

void TextEditActions::refresh()
{
    if (!m_editor)
        return;
    const bool ro = m_editor->isReadOnly();
    const bool sel = m_editor->textCursor().hasSelection();

    m_a.undo->setEnabled(!ro && m_editor->document()->isUndoAvailable());
    m_a.redo->setEnabled(!ro && m_editor->document()->isRedoAvailable());
    m_a.cut->setEnabled(!ro && sel);
    m_a.copy->setEnabled(sel);

    const QMimeData *mime = QApplication::clipboard()->mimeData();
    m_a.paste->setEnabled(!ro && mime &&
                          (mime->hasText() || mime->hasHtml()));
    m_a.pastePlain->setEnabled(!ro && mime && mime->hasText());
    m_a.selectAll->setEnabled(!m_editor->document()->isEmpty());

    for (QAction *fa : std::as_const(m_a.fonts))
        fa->setEnabled(!ro);
    m_a.moreFonts->setEnabled(!ro);
    m_a.styleRegular->setEnabled(!ro);
    m_a.bold->setEnabled(!ro);
    m_a.italic->setEnabled(!ro);
    m_a.underline->setEnabled(!ro);
    m_a.strike->setEnabled(!ro);
    m_a.caseUpper->setEnabled(!ro && sel);
    m_a.caseLower->setEnabled(!ro && sel);
    m_a.caseSwap->setEnabled(!ro && sel);
    m_a.smallCaps->setEnabled(!ro);
    m_a.underlineColor->setEnabled(!ro);
    m_a.textColor->setEnabled(!ro);
    m_a.highlight->setEnabled(!ro);
    m_a.gradient->setEnabled(!ro);
    {
        const Qt::BrushStyle gbs =
            m_editor->textCursor().charFormat().foreground().style();
        m_a.gradient->setChecked(
            gbs == Qt::LinearGradientPattern ||
            gbs == Qt::RadialGradientPattern ||
            gbs == Qt::ConicalGradientPattern);
    }
    m_a.stroke->setEnabled(!ro && sel);
    {
        const QTextCharFormat scf = m_editor->textCursor().charFormat();
        m_a.stroke->setChecked(
            scf.hasProperty(QTextFormat::TextOutline) &&
            scf.textOutline().style() != Qt::NoPen);
    }
    m_a.alignLeft->setEnabled(!ro);
    m_a.alignCenter->setEnabled(!ro);
    m_a.alignRight->setEnabled(!ro);
    m_a.listNone->setEnabled(!ro);
    m_a.indentIncrease->setEnabled(!ro);
    m_a.indentDecrease->setEnabled(!ro);
    for (QAction *sa : std::as_const(m_a.spacing))
        sa->setEnabled(!ro);
    for (QAction *va : std::as_const(m_a.valign))
        va->setEnabled(!ro && sel);
    for (QAction *wa : std::as_const(m_a.wordSpacing))
        wa->setEnabled(!ro);
    for (QAction *la : std::as_const(m_a.letterSpacing))
        la->setEnabled(!ro);
    m_a.insertDate->setEnabled(!ro);
    m_a.insertTime->setEnabled(!ro);
    m_a.insertDateTime->setEnabled(!ro);
    m_a.clearFormat->setEnabled(!ro && sel);
    m_a.specialChars->setEnabled(!ro);

    {
        QTextTable *tbl = m_editor->textCursor().currentTable();
        m_a.tableInsert->setEnabled(!ro);
        m_a.tableRowAbove->setEnabled(!ro && tbl);
        m_a.tableRowBelow->setEnabled(!ro && tbl);
        m_a.tableColLeft->setEnabled(!ro && tbl);
        m_a.tableColRight->setEnabled(!ro && tbl);
        m_a.tableDeleteRow->setEnabled(!ro && tbl && tbl->rows() > 1);
        m_a.tableDeleteCol->setEnabled(!ro && tbl && tbl->columns() > 1);
        m_a.tableDelete->setEnabled(!ro && tbl);
        for (QAction *ta : std::as_const(m_a.tableAlign))
            ta->setEnabled(!ro && tbl);
        m_a.tableBackgroundReset->setEnabled(!ro && tbl);
        m_a.tableBackgroundPick->setEnabled(!ro && tbl);
        m_a.tableBorderReset->setEnabled(!ro && tbl);
        m_a.tableBorderPick->setEnabled(!ro && tbl);
        const Qt::Alignment tal =
            tbl ? tbl->format().alignment() : Qt::Alignment();
        const bool isCenter = tal.testFlag(Qt::AlignHCenter);
        const bool isRight = tal.testFlag(Qt::AlignRight);
        if (m_a.tableAlign.size() == 3) {
            m_a.tableAlign[0]->setChecked(tbl && !isCenter && !isRight);
            m_a.tableAlign[1]->setChecked(isCenter);
            m_a.tableAlign[2]->setChecked(isRight);
        }
    }

    const QTextCharFormat cf = m_editor->textCursor().charFormat();
    m_a.bold->setChecked(cf.fontWeight() >= QFont::Bold);
    m_a.italic->setChecked(cf.fontItalic());
    m_a.underline->setChecked(cf.fontUnderline());
    m_a.strike->setChecked(cf.fontStrikeOut());
    m_a.smallCaps->setChecked(
        cf.fontCapitalization() == QFont::SmallCaps);

    const QTextCharFormat::VerticalAlignment va = cf.verticalAlignment();
    if (m_a.valign.size() == 3) {
        m_a.valign[0]->setChecked(va == QTextCharFormat::AlignTop);
        m_a.valign[1]->setChecked(va == QTextCharFormat::AlignMiddle);
        m_a.valign[2]->setChecked(va == QTextCharFormat::AlignNormal);
    }

    const qreal ws = cf.fontWordSpacing();
    for (QAction *wa : std::as_const(m_a.wordSpacing))
        wa->setChecked(
            qFuzzyCompare(ws + 1.0, wa->data().toReal() + 1.0));

    const qreal lsp = currentLetterSpacing();
    for (QAction *la : std::as_const(m_a.letterSpacing))
        la->setChecked(
            qFuzzyCompare(lsp + 1.0, la->data().toReal() + 1.0));

    const QString fam = m_editor->currentFont().family();
    for (QAction *fa : std::as_const(m_a.fonts))
        fa->setChecked(
            fa->text().compare(fam, Qt::CaseInsensitive) == 0);

    const Qt::Alignment al = m_editor->alignment();
    m_a.alignLeft->setChecked(al.testFlag(Qt::AlignLeft));
    m_a.alignCenter->setChecked(al.testFlag(Qt::AlignHCenter));
    m_a.alignRight->setChecked(al.testFlag(Qt::AlignRight));

    double uniPct = -1.0;
    bool uni = true;
    {
        QTextCursor sc = m_editor->textCursor();
        const int ss = sc.selectionStart();
        const int se = sc.selectionEnd();
        for (QTextBlock sb = m_editor->document()->findBlock(ss);
             sb.isValid() && sb.position() <= se; sb = sb.next()) {
            const int bp = sb.position();
            const int bs = qMax(ss, bp);
            const int be = qMin(se, bp + sb.length() - 1);
            if (sc.hasSelection() && be <= bs)
                continue;
            const QTextBlockFormat sbf = sb.blockFormat();
            if (sbf.lineHeightType() !=
                QTextBlockFormat::ProportionalHeight) {
                uni = false;
                break;
            }
            const qreal lh = sbf.lineHeight() <= 0.0 ? 100.0
                                                     : sbf.lineHeight();
            if (uniPct < 0.0)
                uniPct = lh;
            else if (!qFuzzyCompare(uniPct, lh)) {
                uni = false;
                break;
            }
        }
    }
    for (QAction *sa : std::as_const(m_a.spacing))
        sa->setChecked(uni && uniPct >= 0.0 &&
                       qFuzzyCompare(uniPct, sa->data().toDouble()));

    QTextCursor c = m_editor->textCursor();
    const QTextList *l = c.currentList();
    const QTextListFormat::Style cur =
        l ? l->format().style() : QTextListFormat::Style(0);
    m_a.listNone->setChecked(cur == QTextListFormat::Style(0));
    for (int i = 0; i < m_a.list.size(); ++i)
        m_a.list[i]->setChecked(kListStyles[i] == cur);
    updateUnderlineColorIcon();
}

void TextEditActions::updateColorIcons()
{
    if (!m_editor || !m_a.textColor)
        return;

    const QColor tint = currentTint();
    QColor fill;
    const QBrush fg =
        m_editor->textCursor().charFormat().foreground();
    if (fg.style() == Qt::SolidPattern && fg.color().isValid())
        fill = fg.color();
    if (tint == m_iconTint && fill == m_iconFill)
        return;
    const QIcon ic = textColorIcon(tint, fill);
    if (!ic.isNull()) {
        m_a.textColor->setIcon(ic);
        m_iconTint = tint;
        m_iconFill = fill;
    }
}

void TextEditActions::editTextColor()
{
    if (!m_editor || m_editor->isReadOnly())
        return;

    QColorDialog::ColorDialogOptions options;
    options |= QColorDialog::ShowAlphaChannel;
#ifdef __linux__
    options |= QColorDialog::DontUseNativeDialog;
#endif
    QColor initial = currentTint();
    const QBrush fg = m_editor->textCursor().charFormat().foreground();
    if (fg.style() == Qt::SolidPattern && fg.color().isValid())
        initial = fg.color();
    if (initial.alpha() == 0)
        initial.setAlpha(255);

    const QColor c = QColorDialog::getColor(initial, m_editor,
                                             T("TextTextColor"),
                                             options);
    if (!c.isValid())
        return;

    if (c.alpha() == 0) {
        QTextCharFormat f;
        f.setForeground(QBrush(Qt::NoBrush));
        m_editor->mergeCurrentCharFormat(f);
    } else {
        m_editor->setTextColor(c);
    }
    updateColorIcons();
}

void TextEditActions::editHighlightColor()
{
    if (!m_editor || m_editor->isReadOnly())
        return;

    QColorDialog::ColorDialogOptions options;
    options |= QColorDialog::ShowAlphaChannel;
#ifdef __linux__
    options |= QColorDialog::DontUseNativeDialog;
#endif
    QColor initial(255, 255, 255, 255);
    const QBrush bg = m_editor->textCursor().charFormat().background();
    if (bg.style() == Qt::SolidPattern && bg.color().isValid())
        initial = bg.color();
    if (initial.alpha() == 0)
        initial.setAlpha(255);

    const QColor c = QColorDialog::getColor(initial, m_editor,
                                             T("TextBackgroundColor"),
                                             options);
    if (!c.isValid())
        return;

    QTextCharFormat f;
    f.setBackground(c.alpha() == 0 ? QBrush(Qt::NoBrush)
                                   : QBrush(c));
    m_editor->mergeCurrentCharFormat(f);
}

void TextEditActions::showTextColorMenu(const QPoint &pos)
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    auto *m = new QMenu(m_editor);
    m->setObjectName(QStringLiteral("textTextColorMenu"));

    m->addAction(T("TextColorDefault"), this, [this]() {
        QTextCharFormat f;
        f.setForeground(QBrush(Qt::NoBrush));
        m_editor->mergeCurrentCharFormat(f);
        updateColorIcons();
    });
    m->addAction(T("TextPickColor"), this,
                 [this]() { editTextColor(); });
    connect(m, &QMenu::aboutToHide, m, &QObject::deleteLater);
    m->popup(pos);
}

void TextEditActions::showHighlightMenu(const QPoint &pos)
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    auto *m = new QMenu(m_editor);
    m->setObjectName(QStringLiteral("textHighlightMenu"));

    m->addAction(T("TextHighlightNone"), this, [this]() {
        QTextCharFormat f;
        f.setBackground(QBrush(Qt::NoBrush));
        m_editor->mergeCurrentCharFormat(f);
    });
    m->addAction(T("TextPickColor"), this,
                 [this]() { editHighlightColor(); });
    connect(m, &QMenu::aboutToHide, m, &QObject::deleteLater);
    m->popup(pos);
}

void TextEditActions::editUnderlineColor()
{
    if (!m_editor || m_editor->isReadOnly())
        return;

    QColorDialog::ColorDialogOptions options;
    options |= QColorDialog::ShowAlphaChannel;
#ifdef __linux__
    options |= QColorDialog::DontUseNativeDialog;
#endif
    QColor initial = m_editor->textCursor().charFormat().underlineColor();
    if (!initial.isValid())
        initial = currentTint();
    if (initial.alpha() == 0)
        initial.setAlpha(255);

    const QColor col = QColorDialog::getColor(initial, m_editor,
                                               T("TextUnderlineColor"),
                                               options);
    if (!col.isValid())
        return;
    QTextCharFormat f;
    if (col.alpha() == 0) {
        f.setProperty(QTextFormat::TextUnderlineColor, QVariant());
    } else {
        f.setUnderlineColor(col);
    }
    m_editor->mergeCurrentCharFormat(f);
    refresh();
}

void TextEditActions::showUnderlineColorMenu(const QPoint &pos)
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    auto *m = new QMenu(m_editor);
    m->setObjectName(QStringLiteral("textUnderlineColorMenu"));

    m->addAction(T("TextColorDefault"), this, [this]() {
        QTextCharFormat f;
        f.setProperty(QTextFormat::TextUnderlineColor, QVariant());
        m_editor->mergeCurrentCharFormat(f);
        refresh();
    });
    m->addAction(T("TextPickColor"), this,
                 [this]() { editUnderlineColor(); });
    connect(m, &QMenu::aboutToHide, m, &QObject::deleteLater);
    m->popup(pos);
}

void TextEditActions::updateUnderlineColorIcon()
{
    if (!m_editor || !m_a.underlineColor)
        return;
    const QColor fill =
        m_editor->textCursor().charFormat().underlineColor();
    const QColor tint = currentTint();
    if (tint == m_ulcTint && fill == m_ulcFill)
        return;
    const QIcon ic = underlineColorIcon(tint, fill);
    if (!ic.isNull()) {
        m_a.underlineColor->setIcon(ic);
        m_ulcTint = tint;
        m_ulcFill = fill;
    }
}

static QRectF gradient_ink_rect(QTextDocument *doc,
                                    const QTextCursor &sel)
{
    QRectF ink;
    const bool hasSel = sel.hasSelection();
    const int ss = hasSel ? sel.selectionStart() : 0;
    const int se = hasSel ? sel.selectionEnd()
                          : doc->characterCount() - 1;
    for (QTextBlock b = doc->findBlock(ss);
         b.isValid() && b.position() <= se; b = b.next()) {
        QTextLayout *L = b.layout();
        if (!L || L->lineCount() == 0)
            continue;
        const int bp = b.position();
        int bs = hasSel ? qMax(ss, bp) - bp : 0;
        int be = hasSel ? qMin(se, bp + b.length() - 1) - bp
                        : b.length() - 1;
        const QString blk = b.text();
        while (bs < be && bs < blk.size() && blk.at(bs).isSpace())
            ++bs;
        while (be > bs && be <= blk.size() && blk.at(be - 1).isSpace())
            --be;
        for (int i = 0; i < L->lineCount(); ++i) {
            const QTextLine ln = L->lineAt(i);
            const int ls = ln.textStart();
            const int le = ls + ln.textLength();
            if (be <= ls || bs >= le)
                continue;
            QRectF r;
            if (hasSel) {
                const int a = qMax(bs, ls) - ls;
                const int z = qMin(be, le) - ls;
                qreal x0 = ln.cursorToX(a);
                qreal x1 = ln.cursorToX(z);
                if (x1 < x0)
                    qSwap(x0, x1);
                r = QRectF(QPointF(x0, ln.y()),
                           QPointF(x1, ln.y() + ln.height()));
            } else {
                r = ln.naturalTextRect();
            }
            ink |= r.translated(L->position());
        }
    }
    if (ink.isEmpty() || ink.width() < 1.0)
        return QRectF(0, 0, qMax(1.0, doc->size().width()),
                      qMax(1.0, doc->size().height()));
    return ink;
}

void TextEditActions::applyGradient()
{
    if (!m_editor || m_editor->isReadOnly() || m_gradStops.size() < 2)
        return;
    const QRectF ink =
        gradient_ink_rect(m_editor->document(), m_editor->textCursor());
    const qreal x0 = ink.left();
    const qreal x1 = qMax(ink.left() + 1.0, ink.right());
    const qreal cx = ink.center().x();
    const qreal cy = ink.center().y();
    QBrush br;
    switch (m_gradType) {
    case 1: {
        QLinearGradient g(cx, ink.top(), cx, ink.bottom());
        g.setStops(m_gradStops);
        br = g;
        break;
    }
    case 2: {
        QRadialGradient g(cx, cy, ink.width() / 2.0);
        g.setStops(m_gradStops);
        br = g;
        break;
    }
    case 3: {
        QConicalGradient g(cx, cy, 0.0);
        g.setStops(m_gradStops);
        br = g;
        break;
    }
    default: {
        QLinearGradient g(x0, cy, x1, cy);
        g.setStops(m_gradStops);
        br = g;
        break;
    }
    }
    QTextCharFormat f;
    f.setForeground(br);
    m_editor->mergeCurrentCharFormat(f);
    refresh();
    const QString selTxt = m_editor->textCursor().selectedText();
    blog(LOG_DEBUG,
         "[Text+][grad] apply: type=%d stops=%d ink=(%.0f,%.0f %.0fx%.0f) "
         "hasSel=%d selChars=%d first=0x%x last=0x%x doc=%.0fx%.0f",
         m_gradType, int(m_gradStops.size()), ink.x(), ink.y(),
         ink.width(), ink.height(), selTxt.isEmpty() ? 0 : 1,
         int(selTxt.size()),
         selTxt.isEmpty() ? 0u : uint(selTxt.front().unicode()),
         selTxt.isEmpty() ? 0u : uint(selTxt.back().unicode()),
         m_editor->document()->size().width(),
         m_editor->document()->size().height());
}

void TextEditActions::ensureGradientDefaults(const QBrush &fg)
{
    if (m_gradStops.size() >= 2)
        return;
    QColor c0 = currentTint();
    if (fg.style() == Qt::SolidPattern && fg.color().isValid())
        c0 = fg.color();
    QColor c1;
    if (c0.hslHue() >= 0 && c0.saturation() > 40)
        c1 = QColor::fromHsv((c0.hslHue() + 180) % 360, c0.saturation(),
                             c0.value());
    else
        c1 = c0.lightness() < 128 ? QColor(Qt::white) : QColor(Qt::black);
    m_gradStops.clear();
    m_gradStops.append(QGradientStop(0.0, c0));
    m_gradStops.append(QGradientStop(1.0, c1));
}

void TextEditActions::toggleGradient()
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    if (m_gradMenu)
        m_gradMenu->close();
    const QBrush fg = m_editor->textCursor().charFormat().foreground();
    const Qt::BrushStyle bs = fg.style();
    if (bs == Qt::LinearGradientPattern ||
        bs == Qt::RadialGradientPattern ||
        bs == Qt::ConicalGradientPattern) {
        QTextCharFormat f;
        f.setForeground(QBrush(Qt::NoBrush));
        m_editor->mergeCurrentCharFormat(f);
        refresh();
        blog(LOG_DEBUG, "[Text+][grad] toggle: OFF");
        return;
    }
    ensureGradientDefaults(fg);
    applyGradient();
    blog(LOG_DEBUG, "[Text+][grad] toggle: ON");
}

void TextEditActions::showGradientMenu(const QPoint &pos)
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    if (m_gradMenu)
        m_gradMenu->close();

    bool hadGrad = false;
    const QBrush fg = m_editor->textCursor().charFormat().foreground();
    const Qt::BrushStyle bs = fg.style();
    if (bs == Qt::LinearGradientPattern ||
        bs == Qt::RadialGradientPattern ||
        bs == Qt::ConicalGradientPattern) {
        hadGrad = true;
        const QGradient *g = fg.gradient();
        m_gradStops = g->stops();
        if (bs == Qt::LinearGradientPattern) {
            const auto *lg = static_cast<const QLinearGradient *>(g);
            const QPointF d = lg->finalStop() - lg->start();
            m_gradType = qAbs(d.x()) < qAbs(d.y()) ? 1 : 0;
        } else {
            m_gradType = bs == Qt::RadialGradientPattern ? 2 : 3;
        }
        if (m_gradStops.size() < 2) {
            m_gradType = 0;
            ensureGradientDefaults(fg);
        }
    } else {
        m_gradStops.clear();
        m_gradType = 0;
        ensureGradientDefaults(fg);
    }
    blog(LOG_DEBUG, "[Text+][grad] open: hadGrad=%d stops=%d type=%d "
                   "c0=(%d,%d,%d) cLast=(%d,%d,%d)",
         hadGrad ? 1 : 0, int(m_gradStops.size()), m_gradType,
         m_gradStops.first().second.red(), m_gradStops.first().second.green(),
         m_gradStops.first().second.blue(), m_gradStops.last().second.red(),
         m_gradStops.last().second.green(), m_gradStops.last().second.blue());

    auto *m = new QMenu(m_editor);
    m->setObjectName(QStringLiteral("textGradientMenu"));
    m_gradMenu = m;
    m->installEventFilter(new MenuCloseOnLeave(m));

    auto *titleRow = new MenuRowShell(m);
    titleRow->setObjectName(QStringLiteral("textGradientMenuTitle"));
    auto *titleLay = new QHBoxLayout(titleRow);
    titleLay->setContentsMargins(8, 4, 8, 2);
    titleLay->setSpacing(0);
    auto *titleLabel = new QLabel(T("TextGradient"), titleRow);
    {
        QFont f = titleRow->font();
        f.setWeight(QFont::DemiBold);
        titleLabel->setFont(f);
    }
    titleLay->addWidget(titleLabel);
    titleLay->addStretch(1);
    auto *titleAct = new QWidgetAction(m);
    titleAct->setDefaultWidget(titleRow);
    m->addAction(titleAct);
    m->addSeparator();
    auto rows = std::make_shared<QVector<GradientMenuRow *>>();

    auto *defRow = new GradientMenuRow(T("TextColorDefault"),
                                        QColor(), !hadGrad, m);
    auto *defAct = new QWidgetAction(m);
    defAct->setDefaultWidget(defRow);
    m->addAction(defAct);
    defRow->onActivate = [this, defRow]() {
        QTextCharFormat f;
        f.setForeground(QBrush(Qt::NoBrush));
        m_editor->mergeCurrentCharFormat(f);
        defRow->setChecked(true);
        refresh();
    };
    m->addSeparator();

    const QPointer<GradientMenuRow> defGuard(defRow);
    auto pickRow = [this, m, rows, defGuard](GradientMenuRow *row) {
        const int i = rows->indexOf(row);
        if (i < 0 || i >= m_gradStops.size())
            return;
        QColorDialog::ColorDialogOptions options;
        options |= QColorDialog::ShowAlphaChannel;
#ifdef __linux__
        options |= QColorDialog::DontUseNativeDialog;
#endif
        QColor initial = m_gradStops[i].second;
        if (initial.alpha() == 0)
            initial.setAlpha(255);
        m->close();
        const QColor c = QColorDialog::getColor(initial, m_editor,
                                                T("TextGradient"),
                                                options);
        if (!c.isValid() || i >= m_gradStops.size())
            return;
        blog(LOG_DEBUG,
             "[Text+][grad] pick: i=%d old=(%d,%d,%d) new=(%d,%d,%d)", i,
             m_gradStops[i].second.red(), m_gradStops[i].second.green(),
             m_gradStops[i].second.blue(), c.red(), c.green(), c.blue());
        m_gradStops[i].second = c;
        if (defGuard)
            defGuard->setChecked(false);
        applyGradient();
    };

    for (int i = 0; i < m_gradStops.size(); ++i) {
        auto *row = new GradientMenuRow(T("TextPickColor"),
                                        m_gradStops[i].second, false, m);
        row->onActivate = [pickRow, row]() { pickRow(row); };
        auto *act = new QWidgetAction(m);
        act->setDefaultWidget(row);
        m->addAction(act);
        rows->append(row);
    }

    auto *addRow = new GradientMenuRow(T("TextGradientAdd"),
                                        QColor(), false, m);
    auto *addAct = new QWidgetAction(m);
    addAct->setDefaultWidget(addRow);
    m->addAction(addAct);
    addRow->onActivate = [this, m, addAct, rows, pickRow, defRow]() {
        const int n = m_gradStops.size();
        if (n < 2)
            return;
        const int idx = n / 2;
        const QColor &ca = m_gradStops[idx - 1].second;
        const QColor &cb = m_gradStops[idx].second;
        const QColor col((ca.red() + cb.red()) / 2,
                         (ca.green() + cb.green()) / 2,
                         (ca.blue() + cb.blue()) / 2,
                         (ca.alpha() + cb.alpha()) / 2);
        m_gradStops.insert(idx, QGradientStop(0.0, col));
        const int nn = m_gradStops.size();
        for (int i = 0; i < nn; ++i)
            m_gradStops[i].first = qreal(i) / (nn - 1);

        auto *row = new GradientMenuRow(T("TextPickColor"), col, false, m);
        row->onActivate = [pickRow, row]() { pickRow(row); };
        auto *act = new QWidgetAction(m);
        act->setDefaultWidget(row);
        QAction *anchor = nullptr;
        const QList<QAction *> menuActs = m->actions();
        for (QAction *a : menuActs) {
            auto *wa = qobject_cast<QWidgetAction *>(a);
            if (wa && idx >= 1 && rows->size() > idx - 1 &&
                wa->defaultWidget() == rows->at(idx - 1)) {
                anchor = a;
                break;
            }
        }
        if (anchor)
            m->insertAction(anchor, act);
        else
            m->insertAction(addAct, act);
        rows->insert(idx, row);
        defRow->setChecked(false);
        applyGradient();
    };

    m->addSeparator();
    static const char *const kTypeKeys[4] = {
        "TextGradientLinear", "TextGradientVertical",
        "TextGradientRadial", "TextGradientConical"};
    QVector<GradientMenuRow *> typeRows(4);
    for (int t = 0; t < 4; ++t) {
        auto *row = new GradientMenuRow(T(kTypeKeys[t]), QColor(),
                                         t == m_gradType, m);
        typeRows[t] = row;
        auto *act = new QWidgetAction(m);
        act->setDefaultWidget(row);
        m->addAction(act);
    }
    for (int t = 0; t < 4; ++t) {
        typeRows[t]->onActivate = [this, t, typeRows, defRow]() {
            m_gradType = t;
            for (int k = 0; k < typeRows.size(); ++k)
                if (typeRows[k])
                    typeRows[k]->setChecked(k == t);
            defRow->setChecked(false);
            applyGradient();
        };
    }

    m->addSeparator();
    auto *revRow = new GradientMenuRow(T("TextGradientReverse"),
                                        QColor(), false, m);
    auto *revAct = new QWidgetAction(m);
    revAct->setDefaultWidget(revRow);
    m->addAction(revAct);
    revRow->onActivate = [this, rows]() {
        const QGradientStops old = m_gradStops;
        m_gradStops.clear();
        for (int i = old.size() - 1; i >= 0; --i)
            m_gradStops.append(
                QGradientStop(1.0 - old[i].first, old[i].second));
        for (int i = 0; i < rows->size() && i < m_gradStops.size(); ++i)
            (*rows)[i]->setSwatch(m_gradStops[i].second);
        applyGradient();
    };
    connect(m, &QMenu::aboutToHide, m, &QObject::deleteLater);
    m->popup(pos);
}

static QString stroke_width_text(qreal w)
{
    const int decimals = qFuzzyCompare(w, qreal(qRound(w))) ? 0 : 1;
    return QLocale().toString(w, 'f', decimals) +
           QStringLiteral(" px");
}

QPair<qreal, QColor> TextEditActions::currentStroke() const
{
    if (!m_editor)
        return {0.0, QColor()};
    const QTextCharFormat cf = m_editor->textCursor().charFormat();
    if (!cf.hasProperty(QTextFormat::TextOutline))
        return {0.0, QColor()};
    const QPen pen = cf.textOutline();
    if (pen.style() == Qt::NoPen || pen.widthF() <= 0.0)
        return {0.0, QColor()};
    return {pen.widthF(), pen.color()};
}

void TextEditActions::applyStroke(qreal px, const QColor &color)
{
    if (!m_editor || m_editor->isReadOnly() ||
        !m_editor->textCursor().hasSelection())
        return;
    if (!color.isValid())
        return;
    px = qBound(0.5, px, 40.0);
    m_strokeWidth = px;
    m_strokeColor = color;
    QTextCharFormat f;
    f.setTextOutline(QPen(color, px, Qt::SolidLine, Qt::RoundCap,
                          Qt::RoundJoin));
    m_editor->mergeCurrentCharFormat(f);
    update_stroke_margin(m_editor->document());
    refresh();
    blog(LOG_DEBUG, "[Text+][stroke] apply: w=%.1f color=%s", px,
         color.name().toUtf8().constData());
}

void TextEditActions::clearStroke()
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    const QTextCursor sel = m_editor->textCursor();
    if (!sel.hasSelection())
        return;
    QTextDocument *doc = m_editor->document();
    const int s = sel.selectionStart(), e = sel.selectionEnd();

    struct Run {
        int s, e;
        QTextCharFormat f;
    };
    QVector<Run> runs;
    for (QTextBlock blk = doc->begin(); blk.isValid(); blk = blk.next()) {
        for (auto it = blk.begin(); !it.atEnd(); ++it) {
            const QTextFragment frag = it.fragment();
            if (!frag.isValid())
                continue;
            const int fs = frag.position();
            const int fe = fs + frag.length();
            if (fe <= s)
                continue;
            if (fs >= e)
                break;
            const QTextCharFormat f = frag.charFormat();
            if (!f.hasProperty(QTextFormat::TextOutline))
                continue;
            QTextCharFormat nf = f;
            nf.clearProperty(QTextFormat::TextOutline);
            runs.append({qMax(fs, s), qMin(fe, e), nf});
        }
    }
    if (runs.isEmpty())
        return;

    QTextCursor c(doc);
    c.beginEditBlock();
    for (const Run &r : runs) {
        c.setPosition(r.s);
        c.setPosition(r.e, QTextCursor::KeepAnchor);
        c.setCharFormat(r.f);
    }
    c.endEditBlock();
    update_stroke_margin(doc);
    refresh();
    blog(LOG_DEBUG, "[Text+][stroke] clear: runs=%d", int(runs.size()));
}

void TextEditActions::toggleStroke()
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    if (m_strokeMenu)
        m_strokeMenu->close();
    if (currentStroke().first > 0.0) {
        clearStroke();
        blog(LOG_DEBUG, "[Text+][stroke] toggle: OFF");
        return;
    }
    applyStroke(m_strokeWidth, m_strokeColor);
    blog(LOG_DEBUG, "[Text+][stroke] toggle: ON w=%.1f", m_strokeWidth);
}

void TextEditActions::showStrokeMenu(const QPoint &pos)
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    if (m_strokeMenu)
        m_strokeMenu->close();

    const auto st = currentStroke();
    const bool has = st.first > 0.0;
    const qreal width = has ? st.first : m_strokeWidth;
    const QColor color = has ? st.second : m_strokeColor;

    auto *m = new QMenu(m_editor);
    m->setObjectName(QStringLiteral("textStrokeMenu"));
    m_strokeMenu = m;
    m->installEventFilter(new MenuCloseOnLeave(m));

    auto *titleRow = new MenuRowShell(m);
    titleRow->setObjectName(QStringLiteral("textStrokeMenuTitle"));
    auto *titleLay = new QHBoxLayout(titleRow);
    titleLay->setContentsMargins(8, 4, 8, 2);
    titleLay->setSpacing(0);
    auto *titleLabel = new QLabel(T("TextStroke"), titleRow);
    {
        QFont f = titleRow->font();
        f.setWeight(QFont::DemiBold);
        titleLabel->setFont(f);
    }
    titleLay->addWidget(titleLabel);
    titleLay->addStretch(1);
    auto *titleAct = new QWidgetAction(m);
    titleAct->setDefaultWidget(titleRow);
    m->addAction(titleAct);
    m->addSeparator();

    auto *noneRow = new GradientMenuRow(T("TextHighlightNone"),
                                        QColor(), !has, m);
    auto *noneAct = new QWidgetAction(m);
    noneAct->setDefaultWidget(noneRow);
    m->addAction(noneAct);
    m->addSeparator();

    auto *wRow = new MenuRowShell(m);
    wRow->setObjectName(QStringLiteral("textStrokeWidthRow"));
    wRow->setToolTip(T("TextStroke"));
    auto *wl = new QHBoxLayout(wRow);
    wl->setContentsMargins(8, 2, 8, 2);
    wl->setSpacing(6);
    wl->addWidget(new QLabel(
        T("TextStrokeWidth") + QLatin1Char(':'), wRow));
    wl->addStretch(1);
    auto *wVal = new QLabel(stroke_width_text(width), wRow);
    wVal->setObjectName(QStringLiteral("textStrokeWidthValue"));
    wVal->setAlignment(Qt::AlignCenter);
    wVal->setFixedSize(58, 26);
    wVal->setStyleSheet(QStringLiteral(
        "#textStrokeWidthValue { height: 26px; min-height: 26px;"
        " max-height: 26px; margin: 0px; padding: 0px; }"));
    auto *minus = new QPushButton(wRow);
    minus->setObjectName(QStringLiteral("textStrokeWidthMinus"));
    minus->setFixedSize(24, 26);
    minus->setIconSize(QSize(18, 18));
    minus->setAutoRepeat(true);
    minus->setAutoRepeatDelay(400);
    minus->setAutoRepeatInterval(100);
    minus->setStyleSheet(QStringLiteral(
        "#textStrokeWidthMinus { height: 24px; min-height: 24px;"
        " max-height: 24px; margin: 0px; padding: 0px;"
        " border-right-width: 0px;"
        " border-top-right-radius: 0px;"
        " border-bottom-right-radius: 0px; }"));
    auto *plus = new QPushButton(wRow);
    plus->setObjectName(QStringLiteral("textStrokeWidthPlus"));
    plus->setFixedSize(24, 26);
    plus->setIconSize(QSize(18, 18));
    plus->setAutoRepeat(true);
    plus->setAutoRepeatDelay(400);
    plus->setAutoRepeatInterval(100);
    plus->setStyleSheet(QStringLiteral(
        "#textStrokeWidthPlus { height: 24px; min-height: 24px;"
        " max-height: 24px; margin: 0px; padding: 0px;"
        " border-left-width: 0px;"
        " border-top-left-radius: 0px;"
        " border-bottom-left-radius: 0px; }"));
    const QColor tint = currentTint();
    minus->setIcon(fluentIcon("subtract-16-regular", tint));
    plus->setIcon(fluentIcon("add-16-regular", tint));
    wl->addWidget(minus);
    wl->addWidget(wVal);
    wl->addWidget(plus);
    auto *wAct = new QWidgetAction(m);
    wAct->setDefaultWidget(wRow);
    m->addAction(wAct);
    m->addSeparator();

    auto *colRow = new GradientMenuRow(T("TextPickColor"), color,
                                       false, m);
    auto *colAct = new QWidgetAction(m);
    colAct->setDefaultWidget(colRow);
    m->addAction(colAct);
    const QPointer<GradientMenuRow> noneGuard(noneRow);
    const QPointer<GradientMenuRow> colGuard(colRow);
    const QPointer<QLabel> wValGuard(wVal);

    noneRow->onActivate = [this, noneGuard, wValGuard]() {
        clearStroke();
        if (noneGuard)
            noneGuard->setChecked(true);
        if (wValGuard)
            wValGuard->setText(stroke_width_text(m_strokeWidth));
    };

    auto bump = [this, noneGuard, wValGuard](qreal delta) {
        const auto cur = currentStroke();
        const bool hasNow = cur.first > 0.0;
        const qreal w = qBound(0.5,
            (hasNow ? cur.first : m_strokeWidth) + delta, 40.0);
        applyStroke(w, hasNow ? cur.second : m_strokeColor);
        if (noneGuard)
            noneGuard->setChecked(false);
        if (wValGuard)
            wValGuard->setText(stroke_width_text(w));
    };
    connect(minus, &QPushButton::clicked, this,
            [bump]() { bump(-0.5); });
    connect(plus, &QPushButton::clicked, this,
            [bump]() { bump(0.5); });

    colRow->onActivate = [this, m, colGuard]() {
        const auto cur = currentStroke();
        const bool hasNow = cur.first > 0.0;
        const qreal w = hasNow ? cur.first : m_strokeWidth;
        QColor initial = hasNow ? cur.second : m_strokeColor;
        if (initial.alpha() == 0)
            initial.setAlpha(255);
        m->close();
        QColorDialog::ColorDialogOptions options;
        options |= QColorDialog::ShowAlphaChannel;
#ifdef __linux__
        options |= QColorDialog::DontUseNativeDialog;
#endif
        const QColor c = QColorDialog::getColor(
            initial, m_editor, T("TextStroke"), options);
        if (!c.isValid())
            return;
        applyStroke(w, c);
        if (colGuard)
            colGuard->setSwatch(c);
        blog(LOG_DEBUG, "[Text+][stroke] pick: %s w=%.1f",
             c.name().toUtf8().constData(), w);
    };
    connect(m, &QMenu::aboutToHide, m, &QObject::deleteLater);
    m->popup(pos);
}
