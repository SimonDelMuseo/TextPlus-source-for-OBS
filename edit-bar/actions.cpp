#include "edit-bar.hpp"
#include "special-chars-dialog.hpp"
#include "vertical-align-recalc.hpp"

#include <obs-module.h>

#include <QAction>
#include <QApplication>
#include <QClipboard>
#include <QColorDialog>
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
#include <QMenu>
#include <QMimeData>
#include <QMouseEvent>
#include <QPainter>
#include <QPixmap>
#include <QPolygonF>
#include <QPushButton>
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
#include <QTextLayout>
#include <QTextList>
#include <QTextListFormat>
#include <QTime>
#include <QTimer>
#include <QValidator>
#include <QVector>
#include <QWidgetAction>
#include <functional>

TextEditActions::TextEditActions(QTextEdit *editor, QObject *parent)
    : QObject(parent)
    , m_editor(editor)
{
    m_themeTint = editor ? editor->palette().color(QPalette::Text)
                         : QApplication::palette().color(QPalette::Text);

    m_refreshTimer = new QTimer(this);
    m_refreshTimer->setSingleShot(true);
    m_refreshTimer->setInterval(0);
    connect(m_refreshTimer, &QTimer::timeout, this, [this]() {
        refresh();
        updateColorIcons();
    });
    build();

    if (m_editor) {
        QTextDocument *doc = m_editor->document();
        doc->setUndoRedoEnabled(false);
        recalc_vertical_align(doc);
        doc->setUndoRedoEnabled(true);
    }
    refresh();
    updateColorIcons();
}

void TextEditActions::showSpecialChars()
{
    if (!m_editor)
        return;
    const bool first = !m_specialDlg;
    if (first)
        m_specialDlg = new SpecialCharsDialog(m_editor, m_editor);
    m_specialDlg->show();
    m_specialDlg->raise();
    m_specialDlg->activateWindow();
    if (first) {
        const QPoint c = m_editor->mapToGlobal(m_editor->rect().center());
        m_specialDlg->move(c - QPoint(m_specialDlg->width() / 2,
                                      m_specialDlg->height() / 2));
    }
}

void TextEditActions::requestRefresh()
{
    if (!m_refreshTimer) {
        refresh();
        updateColorIcons();
        return;
    }
    if (!m_refreshTimer->isActive())
        m_refreshTimer->start();
}

void TextEditActions::build()
{
    m_a.undo = new QAction(T("TextUndo") + accel(QKeySequence::Undo), this);
    m_a.undo->setObjectName(QStringLiteral("edit-undo"));
    registerThemeIcon(m_a.undo, "edit-undo");
    connect(m_a.undo, &QAction::triggered, m_editor, &QTextEdit::undo);

    m_a.redo = new QAction(T("TextRedo") + accel(QKeySequence::Redo), this);
    m_a.redo->setObjectName(QStringLiteral("edit-redo"));
    registerThemeIcon(m_a.redo, "edit-redo");
    connect(m_a.redo, &QAction::triggered, m_editor, &QTextEdit::redo);

    m_a.cut = new QAction(T("TextCut") + accel(QKeySequence::Cut), this);
    m_a.cut->setObjectName(QStringLiteral("edit-cut"));
    registerThemeIcon(m_a.cut, "edit-cut");
    connect(m_a.cut, &QAction::triggered, m_editor, &QTextEdit::cut);

    m_a.copy = new QAction(T("TextCopy") + accel(QKeySequence::Copy), this);
    m_a.copy->setObjectName(QStringLiteral("edit-copy"));
    registerThemeIcon(m_a.copy, "edit-copy");
    connect(m_a.copy, &QAction::triggered, m_editor, &QTextEdit::copy);

    m_a.paste =
        new QAction(T("TextPaste") + accel(QKeySequence::Paste), this);
    m_a.paste->setObjectName(QStringLiteral("edit-paste"));
    registerThemeIcon(m_a.paste, "edit-paste");
    connect(m_a.paste, &QAction::triggered, m_editor, &QTextEdit::paste);

    m_a.pastePlain = new QAction(
        T("TextPastePlain") +
            accelSeq(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_V)),
        this);
    m_a.pastePlain->setObjectName(QStringLiteral("edit-paste-plain"));
    connect(m_a.pastePlain, &QAction::triggered, this, [this]() {
        const QString t = QApplication::clipboard()->text();
        if (!t.isEmpty())
            m_editor->textCursor().insertText(t);
    });

    m_a.selectAll = new QAction(
        T("TextSelectAll") + accel(QKeySequence::SelectAll), this);
    m_a.selectAll->setObjectName(QStringLiteral("select-all"));
    registerThemeIcon(m_a.selectAll, "edit-select-all");
    connect(m_a.selectAll, &QAction::triggered, m_editor,
            &QTextEdit::selectAll);

    for (const char *fam : kFontFamilies) {
        const QString name = QString::fromLatin1(fam);
        auto *fa = new QAction(name, this);
        fa->setCheckable(true);
        QFont itemFont = QApplication::font();
        itemFont.setFamily(name);
        fa->setFont(itemFont);
        connect(fa, &QAction::triggered, this, [this, name]() {
            QFont f = m_editor->currentFont();
            f.setFamily(name);
            m_editor->setCurrentFont(f);
            refresh();
        });
        m_a.fonts.append(fa);
    }

    m_a.moreFonts = new QAction(T("TextMoreFonts"), this);
    registerThemeIcon(m_a.moreFonts, "preferences-desktop-font");
    connect(m_a.moreFonts, &QAction::triggered, this, [this]() {
        bool ok = false;
        const QFont f = QFontDialog::getFont(&ok, m_editor->currentFont(),
                                             m_editor, T("TextFont"));
        if (ok)
            m_editor->setCurrentFont(f);
    });

    m_a.styleRegular = new QAction(T("TextStyleRegular"), this);
    m_a.styleRegular->setObjectName(QStringLiteral("format-regular"));
    connect(m_a.styleRegular, &QAction::triggered, this, [this]() {
        QTextCharFormat f;
        f.setFontWeight(QFont::Normal);
        f.setFontItalic(false);
        f.setFontUnderline(false);
        f.setFontStrikeOut(false);
        m_editor->mergeCurrentCharFormat(f);
    });

    m_a.bold = new QAction(T("TextBold"), this);
    m_a.bold->setCheckable(true);
    m_a.bold->setObjectName(QStringLiteral("format-bold"));
    connect(m_a.bold, &QAction::triggered, this, [this]() {
        QTextCharFormat f;
        f.setFontWeight(m_editor->textCursor().charFormat().fontWeight() >=
                                QFont::Bold
                            ? QFont::Normal
                            : QFont::Bold);
        m_editor->mergeCurrentCharFormat(f);
    });

    m_a.italic = new QAction(T("TextItalic"), this);
    m_a.italic->setCheckable(true);
    m_a.italic->setObjectName(QStringLiteral("format-italic"));
    connect(m_a.italic, &QAction::triggered, this, [this]() {
        QTextCharFormat f;
        f.setFontItalic(
            !m_editor->textCursor().charFormat().fontItalic());
        m_editor->mergeCurrentCharFormat(f);
    });

    m_a.underline = new QAction(T("TextUnderline"), this);
    m_a.underline->setCheckable(true);
    m_a.underline->setObjectName(QStringLiteral("format-underline"));
    connect(m_a.underline, &QAction::triggered, this, [this]() {
        QTextCharFormat f;
        f.setFontUnderline(
            !m_editor->textCursor().charFormat().fontUnderline());
        m_editor->mergeCurrentCharFormat(f);
    });

    m_a.strike = new QAction(T("TextStrike"), this);
    m_a.strike->setCheckable(true);
    m_a.strike->setObjectName(QStringLiteral("format-strike"));
    connect(m_a.strike, &QAction::triggered, this, [this]() {
        QTextCharFormat f;
        f.setFontStrikeOut(
            !m_editor->textCursor().charFormat().fontStrikeOut());
        m_editor->mergeCurrentCharFormat(f);
    });

    m_a.caseUpper = new QAction(T("TextCaseUpper"), this);
    m_a.caseLower = new QAction(T("TextCaseLower"), this);
    m_a.caseSwap = new QAction(T("TextCaseSwap"), this);
    auto applyCase = [this](int mode) {
        QTextCursor c = m_editor->textCursor();
        if (!c.hasSelection())
            return;
        QTextDocument *doc = m_editor->document();
        c.beginEditBlock();
        QTextBlock b = doc->findBlock(c.selectionStart());
        while (b.isValid() && b.position() <= c.selectionEnd()) {
            const int bs = qMax(c.selectionStart(), b.position());
            const int be = qMin(c.selectionEnd(),
                                b.position() + b.length() - 1);
            if (be > bs) {
                QTextCursor bc(doc);
                bc.setPosition(bs);
                bc.setPosition(be, QTextCursor::KeepAnchor);
                const QString t = bc.selectedText();
                QString out;
                out.reserve(t.size());
                for (const QChar &ch : t) {
                    if (mode == 0)
                        out += ch.toUpper();
                    else if (mode == 1)
                        out += ch.toLower();
                    else if (ch.isUpper())
                        out += ch.toLower();
                    else if (ch.isLower())
                        out += ch.toUpper();
                    else
                        out += ch;
                }
                bc.insertText(out);
            }
            b = b.next();
        }
        c.endEditBlock();
        refresh();
    };
    connect(m_a.caseUpper, &QAction::triggered, this,
            [applyCase]() { applyCase(0); });
    connect(m_a.caseLower, &QAction::triggered, this,
            [applyCase]() { applyCase(1); });
    connect(m_a.caseSwap, &QAction::triggered, this,
            [applyCase]() { applyCase(2); });

    m_a.smallCaps = new QAction(T("TextSmallCaps"), this);
    m_a.smallCaps->setCheckable(true);
    connect(m_a.smallCaps, &QAction::triggered, this, [this]() {
        if (!m_editor || m_editor->isReadOnly())
            return;
        const bool on = m_editor->textCursor().charFormat()
                            .fontCapitalization() == QFont::SmallCaps;
        QTextCharFormat f;
        f.setFontCapitalization(on ? QFont::MixedCase : QFont::SmallCaps);
        m_editor->mergeCurrentCharFormat(f);
        refresh();
    });
    m_a.underlineColor = new QAction(T("TextUnderlineColor"), this);
    m_a.textColor = new QAction(T("TextTextColor"), this);
    m_a.highlight = new QAction(T("TextBackgroundColor"), this);

    m_a.gradient = new QAction(T("TextGradient"), this);
    m_a.gradient->setCheckable(true);
    m_a.stroke = new QAction(T("TextStroke"), this);
    m_a.stroke->setCheckable(true);

    m_a.alignLeft = new QAction(
        T("TextAlignLeft") +
            accelSeq(QKeySequence(Qt::CTRL | Qt::Key_L)),
        this);
    m_a.alignLeft->setCheckable(true);
    connect(m_a.alignLeft, &QAction::triggered, this,
            [this]() { m_editor->setAlignment(Qt::AlignLeft); });

    m_a.alignCenter = new QAction(
        T("TextAlignCenter") +
            accelSeq(QKeySequence(Qt::CTRL | Qt::Key_E)),
        this);
    m_a.alignCenter->setCheckable(true);
    connect(m_a.alignCenter, &QAction::triggered, this,
            [this]() { m_editor->setAlignment(Qt::AlignHCenter); });

    m_a.alignRight = new QAction(
        T("TextAlignRight") +
            accelSeq(QKeySequence(Qt::CTRL | Qt::Key_R)),
        this);
    m_a.alignRight->setCheckable(true);
    connect(m_a.alignRight, &QAction::triggered, this,
            [this]() { m_editor->setAlignment(Qt::AlignRight); });

    m_a.listNone = new QAction(T("TextListNone"), this);
    m_a.listNone->setCheckable(true);
    connect(m_a.listNone, &QAction::triggered, this, [this]() {
        QTextCursor c = m_editor->textCursor();
        if (QTextList *l = c.block().textList()) {
            c.beginEditBlock();
            const int n = l->count();
            for (int i = 0; i < n; ++i)
                l->removeItem(0);
            c.endEditBlock();
        }
        refresh();
    });

    for (int i = 0; i < 8; ++i) {
        QAction *la = new QAction(T(kListKeys[i]), this);
        la->setCheckable(true);
        const QTextListFormat::Style st = kListStyles[i];
        connect(la, &QAction::triggered, this, [this, st]() {
            QTextCursor c = m_editor->textCursor();
            c.beginEditBlock();
            if (QTextList *l = c.currentList()) {
                QTextListFormat f = l->format();
                f.setStyle(st);
                l->setFormat(f);
            } else {
                c.createList(st);
            }
            c.endEditBlock();
            refresh();
        });
        m_a.list.append(la);
    }

    m_a.indentIncrease = new QAction(T("TextIndentIncrease"), this);
    registerThemeIcon(m_a.indentIncrease, "format-indent-more");
    connect(m_a.indentIncrease, &QAction::triggered, this, [this]() {
        QTextCursor c = m_editor->textCursor();
        QTextBlockFormat bf = c.block().blockFormat();
        bf.setIndent(bf.indent() + 1);
        c.beginEditBlock();
        c.setBlockFormat(bf);
        c.endEditBlock();
    });

    m_a.indentDecrease = new QAction(T("TextIndentDecrease"), this);
    registerThemeIcon(m_a.indentDecrease, "format-indent-less");
    connect(m_a.indentDecrease, &QAction::triggered, this, [this]() {
        QTextCursor c = m_editor->textCursor();
        const QTextBlockFormat bf = c.block().blockFormat();
        c.beginEditBlock();
        if (bf.indent() > 0) {
            QTextBlockFormat f = bf;
            f.setIndent(bf.indent() - 1);
            c.setBlockFormat(f);
        } else if (QTextList *l = c.block().textList()) {
            const int n = l->count();
            for (int i = 0; i < n; ++i)
                l->removeItem(0);
        }
        c.endEditBlock();
    });

    for (int i = 0; i < 10; ++i) {
        auto *sa = new QAction(T(kSpacingKeys[i]), this);
        sa->setCheckable(true);
        sa->setData(kSpacingPcts[i]);
        connect(sa, &QAction::triggered, this,
                [this, pct = kSpacingPcts[i]]() {
                    applyLineSpacing(pct / 100.0);
                });
        m_a.spacing.append(sa);
    }

    static const char *const kValignKeys[3] = {
        "TextVerticalTop", "TextVerticalMiddle", "TextVerticalBottom"};
    for (int i = 0; i < 3; ++i) {
        auto *va = new QAction(T(kValignKeys[i]), this);
        va->setCheckable(true);
        connect(va, &QAction::triggered, this,
                [this, i]() { applyVerticalAlign(i); });
        m_a.valign.append(va);
    }

    for (qreal px : kWordSpacingPx) {
        const QString label = px == 0.0
                                  ? T("TextWordSpacingNormal")
                                  : QString::number(px) +
                                        QStringLiteral(" px");
        auto *wa = new QAction(label, this);
        wa->setCheckable(true);
        wa->setData(px);
        connect(wa, &QAction::triggered, this,
                [this, px]() { applyWordSpacing(px); });
        m_a.wordSpacing.append(wa);
    }

    for (qreal px : kLetterSpacingPx) {
        const QString label = px == 0.0
                                  ? T("TextWordSpacingNormal")
                                  : QLocale().toString(px) +
                                        QStringLiteral(" px");
        auto *la = new QAction(label, this);
        la->setCheckable(true);
        la->setData(px);
        connect(la, &QAction::triggered, this,
                [this, px]() { applyLetterSpacing(px); });
        m_a.letterSpacing.append(la);
    }

    m_a.insertDate = new QAction(T("TextInsertDate"), this);
    connect(m_a.insertDate, &QAction::triggered, this, [this]() {
        m_editor->textCursor().insertText(
            QLocale().toString(QDate::currentDate(), QLocale::ShortFormat));
    });
    m_a.insertTime = new QAction(T("TextInsertTime"), this);
    connect(m_a.insertTime, &QAction::triggered, this, [this]() {
        m_editor->textCursor().insertText(
            QLocale().toString(QTime::currentTime(), QLocale::ShortFormat));
    });
    m_a.insertDateTime = new QAction(T("TextInsertDateTime"), this);
    connect(m_a.insertDateTime, &QAction::triggered, this, [this]() {
        m_editor->textCursor().insertText(QLocale().toString(
            QDateTime::currentDateTime(), QLocale::ShortFormat));
    });

    m_a.specialChars = new QAction(
        T("TextSpecialChars") +
            accelSeq(QKeySequence(Qt::CTRL | Qt::Key_S)),
        this);
    connect(m_a.specialChars, &QAction::triggered, this,
            &TextEditActions::showSpecialChars);

    m_a.tableInsert = new QAction(T("TextTableInsert"), this);
    connect(m_a.tableInsert, &QAction::triggered, this,
            &TextEditActions::showInsertTableDialog);
    m_a.tableRowAbove = new QAction(T("TextTableRowAbove"), this);
    connect(m_a.tableRowAbove, &QAction::triggered, this,
            [this]() { insertTableRow(false); });
    m_a.tableRowBelow = new QAction(T("TextTableRowBelow"), this);
    connect(m_a.tableRowBelow, &QAction::triggered, this,
            [this]() { insertTableRow(true); });
    m_a.tableColLeft = new QAction(T("TextTableColumnLeft"), this);
    connect(m_a.tableColLeft, &QAction::triggered, this,
            [this]() { insertTableColumn(false); });
    m_a.tableColRight = new QAction(T("TextTableColumnRight"), this);
    connect(m_a.tableColRight, &QAction::triggered, this,
            [this]() { insertTableColumn(true); });
    m_a.tableDeleteRow = new QAction(T("TextTableDeleteRow"), this);
    connect(m_a.tableDeleteRow, &QAction::triggered, this,
            &TextEditActions::deleteTableRow);
    m_a.tableDeleteCol = new QAction(T("TextTableDeleteColumn"), this);
    connect(m_a.tableDeleteCol, &QAction::triggered, this,
            &TextEditActions::deleteTableColumn);
    m_a.tableDelete = new QAction(T("TextTableDelete"), this);
    connect(m_a.tableDelete, &QAction::triggered, this,
            &TextEditActions::deleteTable);

    static const char *const kTableAlignKeys[3] = {
        "TextAlignLeft", "TextAlignCenter", "TextAlignRight"};
    for (int i = 0; i < 3; ++i) {
        auto *ta = new QAction(T(kTableAlignKeys[i]), this);
        ta->setCheckable(true);
        connect(ta, &QAction::triggered, this,
                [this, i]() { applyTableAlign(i); });
        m_a.tableAlign.append(ta);
    }

    m_a.tableBackgroundReset = new QAction(T("TextColorDefault"), this);
    connect(m_a.tableBackgroundReset, &QAction::triggered, this,
            [this]() { applyTableBackground(QColor()); });
    m_a.tableBackgroundPick = new QAction(T("TextPickColor"), this);
    connect(m_a.tableBackgroundPick, &QAction::triggered, this,
            &TextEditActions::editTableBackground);

    m_a.tableBorderReset = new QAction(T("TextColorDefault"), this);
    connect(m_a.tableBorderReset, &QAction::triggered, this,
            [this]() { applyTableBorder(QColor()); });
    m_a.tableBorderPick = new QAction(T("TextPickColor"), this);
    connect(m_a.tableBorderPick, &QAction::triggered, this,
            &TextEditActions::editTableBorder);

    auto bind = [this](const QKeySequence &seq, QAction *act) {
        auto *sc = new QShortcut(seq, m_editor);
        sc->setContext(Qt::WidgetShortcut);
        connect(sc, &QShortcut::activated, act, &QAction::trigger);
    };
    bind(QKeySequence(Qt::CTRL | Qt::SHIFT | Qt::Key_V), m_a.pastePlain);
    bind(QKeySequence(Qt::CTRL | Qt::Key_L), m_a.alignLeft);
    bind(QKeySequence(Qt::CTRL | Qt::Key_E), m_a.alignCenter);
    bind(QKeySequence(Qt::CTRL | Qt::Key_R), m_a.alignRight);
    bind(QKeySequence(Qt::CTRL | Qt::Key_S), m_a.specialChars);

    m_a.clearFormat = new QAction(T("TextClearFormat"), this);
    registerThemeIcon(m_a.clearFormat, "edit-clear");
    connect(m_a.clearFormat, &QAction::triggered, this, [this]() {
        QTextCursor cur = m_editor->textCursor();
        if (!cur.hasSelection())
            return;
        cur.beginEditBlock();
        QTextCharFormat def;
        def.setFont(m_editor->font());
        cur.setCharFormat(def);
        cur.endEditBlock();
    });

    QList<QAction *> all = {
        m_a.undo,        m_a.redo,           m_a.cut,
        m_a.copy,        m_a.paste,          m_a.pastePlain,
        m_a.selectAll,   m_a.moreFonts,      m_a.styleRegular,
        m_a.bold,        m_a.italic,         m_a.underline,
        m_a.strike,      m_a.caseUpper,      m_a.caseLower,
        m_a.caseSwap,    m_a.textColor,      m_a.highlight,
        m_a.gradient,    m_a.stroke,
        m_a.alignLeft,   m_a.alignCenter,    m_a.alignRight,
        m_a.listNone,    m_a.indentIncrease, m_a.indentDecrease,
        m_a.insertDate,  m_a.insertTime,     m_a.insertDateTime,
        m_a.clearFormat,
        m_a.specialChars, m_a.smallCaps,     m_a.underlineColor,
        m_a.tableInsert,  m_a.tableRowAbove, m_a.tableRowBelow,
        m_a.tableColLeft, m_a.tableColRight, m_a.tableDeleteRow,
        m_a.tableDeleteCol, m_a.tableDelete,
        m_a.tableBackgroundReset, m_a.tableBackgroundPick,
        m_a.tableBorderReset, m_a.tableBorderPick,
    };
    for (QAction *a : all) {
        QString tip = a->text();
        tip.replace(QLatin1Char('\t'), QStringLiteral("    "));
        a->setToolTip(tip);
    }
    for (QAction *la : std::as_const(m_a.list))
        la->setToolTip(la->text());
    for (QAction *sa : std::as_const(m_a.spacing))
        sa->setToolTip(sa->text());
    for (QAction *va : std::as_const(m_a.valign))
        va->setToolTip(va->text());
    for (QAction *wa : std::as_const(m_a.wordSpacing))
        wa->setToolTip(wa->text());
    for (QAction *la : std::as_const(m_a.letterSpacing))
        la->setToolTip(la->text());
    for (QAction *ta : std::as_const(m_a.tableAlign))
        ta->setToolTip(ta->text());

    m_paintedIcons = {
        {m_a.pastePlain, GPastePlain},
        {m_a.styleRegular, GRegular},
        {m_a.bold, GBold},
        {m_a.italic, GItalic},
        {m_a.underline, GUnderline},
        {m_a.strike, GStrike},
        {m_a.alignLeft, GAlignLeft},
        {m_a.alignCenter, GAlignCenter},
        {m_a.alignRight, GAlignRight},
        {m_a.listNone, GListNone},
        {m_a.indentIncrease, GIndentMore},
        {m_a.indentDecrease, GIndentLess},
        {m_a.insertDate, GInsert},
        {m_a.insertTime, GInsert},
        {m_a.insertDateTime, GInsert},
        {m_a.specialChars, GSpecialChars},
        {m_a.clearFormat, GClearFormat},
        {m_a.highlight, GHighlightNone},
        {m_a.gradient, GGradient},
        {m_a.stroke, GStroke},
        {m_a.undo, GUndo},
        {m_a.redo, GRedo},
        {m_a.cut, GCut},
        {m_a.copy, GCopy},
        {m_a.paste, GPaste},
        {m_a.selectAll, GSelectAll},
        {m_a.smallCaps, GSmallCaps},
    };
    buildPaintedIcons();

    connect(m_editor->document(), &QTextDocument::undoAvailable,
            this, [this]() { requestRefresh(); });
    connect(m_editor->document(), &QTextDocument::redoAvailable,
            this, [this]() { requestRefresh(); });
    connect(m_editor, &QTextEdit::textChanged,
            this, [this]() { requestRefresh(); });
    connect(m_editor, &QTextEdit::selectionChanged,
            this, [this]() { requestRefresh(); });
    connect(m_editor, &QTextEdit::cursorPositionChanged,
            this, [this]() { requestRefresh(); });
    connect(m_editor, &QTextEdit::currentCharFormatChanged, this,
            [this](const QTextCharFormat &) { requestRefresh(); });
    connect(QApplication::clipboard(), &QClipboard::dataChanged,
            this, [this]() { requestRefresh(); });
}

void TextEditActions::registerThemeIcon(QAction *action,
                                        const char *themeName)
{
    const QString name = QString::fromUtf8(themeName);
    m_themeIcons.append(qMakePair(action, name));
    const QIcon icon = QIcon::fromTheme(name);
    if (!icon.isNull())
        action->setIcon(icon);
}

void TextEditActions::applyThemeIcons()
{
    for (const auto &entry : std::as_const(m_themeIcons)) {
        const QIcon icon = QIcon::fromTheme(entry.second);
        if (!icon.isNull())
            entry.first->setIcon(icon);
    }
    buildPaintedIcons();
    updateUnderlineColorIcon();
}

void TextEditActions::setThemeTint(const QColor &tint, bool repaint)
{
    if (!tint.isValid() || tint == m_themeTint)
        return;
    m_themeTint = tint;
    if (repaint) {
        buildPaintedIcons();
        updateColorIcons();
    }
}

QColor TextEditActions::currentTint() const
{
    if (m_themeTint.isValid())
        return m_themeTint;
    return QApplication::palette().color(QPalette::Text);
}

void TextEditActions::buildPaintedIcons()
{
    if (!m_editor)
        return;
    const QColor c = currentTint();
    for (const auto &e : std::as_const(m_paintedIcons)) {
        if (!e.first)
            continue;
        const char *name = nullptr;
        switch (e.second) {
        case GIndentMore:
            name = "text-indent-increase-16-regular";
            break;
        case GIndentLess:
            name = "text-indent-decrease-16-regular";
            break;
        case GBold:
            name = "text-bold-16-regular";
            break;
        case GItalic:
            name = "text-italic-16-regular";
            break;
        case GUnderline:
            name = "text-underline-16-filled";
            break;
        case GStrike:
            name = "text-strikethrough-16-regular";
            break;
        case GRegular:
            name = "text-16-regular";
            break;
        case GAlignLeft:
            name = "text-align-left-16-regular";
            break;
        case GAlignCenter:
            name = "text-align-center-16-regular";
            break;
        case GAlignRight:
            name = "text-align-right-16-regular";
            break;
        case GInsert:
            name = "calendar-clock-16-regular";
            break;
        case GPastePlain:
            name = "clipboard-letter-16-regular";
            break;
        case GListNone:
            name = "apps-list-20-regular";
            break;
        case GSpecialChars:
            name = "symbols-16-regular";
            break;
        case GClearFormat:
            name = "eraser-20-regular";
            break;
        case GHighlightNone:
            name = "highlight-16-regular";
            break;
        case GGradient:
            name = "color-16-regular";
            break;
        case GStroke:
            name = "color-line-16-regular";
            break;
        case GUndo:
            name = "arrow-undo-16-regular";
            break;
        case GRedo:
            name = "arrow-redo-16-regular";
            break;
        case GCut:
            name = "cut-16-regular";
            break;
        case GCopy:
            name = "copy-16-regular";
            break;
        case GPaste:
            name = "clipboard-paste-16-regular";
            break;
        case GSelectAll:
            name = "app-folder-hint-20-regular";
            break;
        case GSmallCaps:
            name = "text-case-uppercase-20-regular";
            break;
        }
        if (!name)
            continue;
        const QIcon ic = fluentIcon(name, c);
        if (!ic.isNull())
            e.first->setIcon(ic);
    }
}
