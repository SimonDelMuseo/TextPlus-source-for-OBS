#include "edit-bar.hpp"
#include "special-chars-dialog.hpp"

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
#include <QValidator>
#include <QVector>
#include <QWidgetAction>
#include <functional>

EditTextBar::EditTextBar(TextEditActions *acts, QWidget *parent)
    : QWidget(parent)
    , m_acts(acts)
{
    setObjectName(QStringLiteral("textEditBar"));
    m_acts->setThemeTint(palette().color(QPalette::Text));
    setSizePolicy(QSizePolicy::Preferred, QSizePolicy::Preferred);

    auto *lay = new BarFlowLayout(this);
    lay->setContentsMargins(14, 1, 14, 7);
    lay->setSpacing(3);
    const TextActions &a = acts->actions();

    QHBoxLayout *g = nullptr;
    auto newGroup = [this, lay]() -> QHBoxLayout * {
        auto *cont = new QWidget(this);
        auto *gl = new QHBoxLayout(cont);
        gl->setContentsMargins(0, 0, 0, 0);
        gl->setSpacing(0);
        lay->addWidget(cont);
        return gl;
    };

    auto addBtn = [](QHBoxLayout *grp, QAction *act, int iconPx) {
        auto *b = new QPushButton(grp->parentWidget());
        b->setFixedSize(26, 26);
        b->setIconSize(QSize(iconPx, iconPx));
        auto sync = [b, act]() {
            b->setIcon(act->icon());
            b->setEnabled(act->isEnabled());
            b->setToolTip(act->toolTip());
        };
        sync();
        connect(act, &QAction::changed, b, sync);
        connect(b, &QPushButton::clicked, act, &QAction::trigger);
        grp->addWidget(b);
    };

    auto addSep = [this, lay]() {
        auto *sep = new QFrame(this);
        sep->setFrameShape(QFrame::VLine);
        sep->setFrameShadow(QFrame::Plain);
        sep->setFixedHeight(18);
        lay->addWidget(sep);
    };

    auto addMenuBtn = [](QHBoxLayout *grp, const char *objName,
                         const QString &tip, const QIcon &icon,
                         QMenu *menu) {
        auto *b = new QPushButton(grp->parentWidget());
        b->setObjectName(QString::fromUtf8(objName));
        b->setToolTip(tip);
        b->setFixedSize(26, 26);
        b->setIconSize(QSize(18, 18));
        b->setIcon(icon);
        connect(b, &QPushButton::clicked, b, [b, menu]() {
            menu->popup(b->mapToGlobal(QPoint(0, b->height())));
        });
        grp->addWidget(b);
        return b;
    };

    g = newGroup();
    addBtn(g, a.undo, 18);
    addBtn(g, a.redo, 18);
    addBtn(g, a.cut, 18);
    addBtn(g, a.copy, 18);
    addBtn(g, a.paste, 18);
    addBtn(g, a.pastePlain, 18);
    addBtn(g, a.selectAll, 18);
    addBtn(g, a.clearFormat, 18);
    addSep();

    g = newGroup();
    m_fontBtn = new FontBtn(this);
    m_fontBtn->setObjectName(QStringLiteral("textFontButton"));
    m_fontBtn->setFixedHeight(26);
    m_fontBtn->setStyleSheet(QStringLiteral(
        "#textFontButton { height: 24px; max-height: 24px;"
        " min-height: 24px; margin: 0px; padding: 0px; }"));
    auto *fontMenu = new FontMenu(this);
    for (QAction *fa : a.fonts)
        fontMenu->addAction(fa);
    fontMenu->addSeparator();
    fontMenu->addAction(a.moreFonts);
    connect(m_fontBtn, &QPushButton::clicked, this, [this, fontMenu]() {
        fontMenu->popup(
            m_fontBtn->mapToGlobal(QPoint(0, m_fontBtn->height())));
    });
    connect(fontMenu, &QMenu::aboutToShow, acts,
            &TextEditActions::refresh);
    connect(a.moreFonts, &QAction::changed, this, [this]() {
        if (m_fontBtn)
            m_fontBtn->setEnabled(
                m_acts->actions().moreFonts->isEnabled());
    });
    g->addWidget(m_fontBtn);
    updateFontButton();
    m_fontBtn->setEnabled(a.moreFonts->isEnabled());
    connect(acts->editor(), &QTextEdit::currentCharFormatChanged, this,
            [this](const QTextCharFormat &) { updateFontButton(); });
    m_fontSizeGroup = new FontSizeGroup(acts, this);
    g->addWidget(m_fontSizeGroup);
    m_tcBtn = new QPushButton(this);
    m_tcBtn->setObjectName(QStringLiteral("textTextColorButton"));
    m_tcBtn->setFixedSize(26, 26);
    m_tcBtn->setIconSize(QSize(18, 18));
    auto syncTc = [this]() {
        if (!m_tcBtn)
            return;
        const QAction *tc = m_acts->actions().textColor;
        if (!tc)
            return;
        m_tcBtn->setIcon(tc->icon());
        m_tcBtn->setToolTip(tc->toolTip());
        m_tcBtn->setEnabled(tc->isEnabled());
    };
    syncTc();
    connect(a.textColor, &QAction::changed, m_tcBtn, syncTc);
    connect(m_tcBtn, &QPushButton::clicked, this, [this]() {
        m_acts->showTextColorMenu(
            m_tcBtn->mapToGlobal(QPoint(0, m_tcBtn->height())));
    });
    g->addWidget(m_tcBtn);

    m_gradientBtn = new QPushButton(this);
    m_gradientBtn->setObjectName(QStringLiteral("textGradientButton"));
    m_gradientBtn->setFixedSize(26, 26);
    m_gradientBtn->setIconSize(QSize(18, 18));
    m_gradientBtn->setCheckable(true);
    auto syncGrad = [this]() {
        if (!m_gradientBtn || !m_acts)
            return;
        const QAction *ga = m_acts->actions().gradient;
        if (!ga)
            return;
        m_gradientBtn->setIcon(ga->icon());
        m_gradientBtn->setEnabled(ga->isEnabled());
        m_gradientBtn->setChecked(ga->isChecked());
    };
    syncGrad();
    connect(a.gradient, &QAction::changed, m_gradientBtn, syncGrad);
    connect(m_gradientBtn, &QPushButton::clicked, this, [this]() {
        if (m_acts)
            m_acts->toggleGradient();
    });
    new MenuHoverOpen(
        m_gradientBtn, 350,
        [this]() {
            if (m_acts && m_gradientBtn && isEnabled())
                m_acts->showGradientMenu(m_gradientBtn->mapToGlobal(
                    QPoint(0, m_gradientBtn->height())));
        },
        this);
    g->addWidget(m_gradientBtn);

    m_strokeBtn = new QPushButton(this);
    m_strokeBtn->setObjectName(QStringLiteral("textStrokeButton"));
    m_strokeBtn->setFixedSize(26, 26);
    m_strokeBtn->setIconSize(QSize(18, 18));
    m_strokeBtn->setCheckable(true);
    auto syncStroke = [this]() {
        if (!m_strokeBtn || !m_acts)
            return;
        const QAction *sa = m_acts->actions().stroke;
        if (!sa)
            return;
        m_strokeBtn->setIcon(sa->icon());
        m_strokeBtn->setEnabled(sa->isEnabled());
        m_strokeBtn->setChecked(sa->isChecked());
    };
    syncStroke();
    connect(a.stroke, &QAction::changed, m_strokeBtn, syncStroke);
    connect(m_strokeBtn, &QPushButton::clicked, this, [this]() {
        if (m_acts)
            m_acts->toggleStroke();
    });
    new MenuHoverOpen(
        m_strokeBtn, 350,
        [this]() {
            if (m_acts && m_strokeBtn && isEnabled())
                m_acts->showStrokeMenu(m_strokeBtn->mapToGlobal(
                    QPoint(0, m_strokeBtn->height())));
        },
        this);
    g->addWidget(m_strokeBtn);

    m_hlBtn = new QPushButton(this);
    m_hlBtn->setObjectName(QStringLiteral("textHighlightButton"));
    m_hlBtn->setToolTip(T("TextBackgroundColor"));
    m_hlBtn->setFixedSize(26, 26);
    m_hlBtn->setIconSize(QSize(18, 18));
    auto syncHl = [this]() {
        if (!m_hlBtn)
            return;
        const QAction *ha = m_acts->actions().highlight;
        if (!ha)
            return;
        m_hlBtn->setToolTip(ha->toolTip());
        m_hlBtn->setEnabled(ha->isEnabled());
    };
    syncHl();
    connect(a.highlight, &QAction::changed, m_hlBtn, syncHl);
    connect(m_hlBtn, &QPushButton::clicked, this, [this]() {
        m_acts->showHighlightMenu(
            m_hlBtn->mapToGlobal(QPoint(0, m_hlBtn->height())));
    });
    g->addWidget(m_hlBtn);
    updateHighlightIcon();
    connect(acts->editor(), &QTextEdit::currentCharFormatChanged, this,
            [this](const QTextCharFormat &) { updateHighlightIcon(); });
    addSep();

    g = newGroup();
    addBtn(g, a.styleRegular, 18);
    addBtn(g, a.bold, 18);
    addBtn(g, a.italic, 18);
    addBtn(g, a.strike, 18);
    addBtn(g, a.underline, 18);

    auto *ulcBtn = new QPushButton(this);
    ulcBtn->setObjectName(QStringLiteral("textUnderlineColorButton"));
    ulcBtn->setFixedSize(26, 26);
    ulcBtn->setIconSize(QSize(18, 18));
    auto syncUlc = [this, ulcBtn]() {
        if (!ulcBtn)
            return;
        const QAction *uc = m_acts->actions().underlineColor;
        if (!uc)
            return;
        ulcBtn->setIcon(uc->icon());
        ulcBtn->setToolTip(uc->toolTip());
        ulcBtn->setEnabled(uc->isEnabled());
    };
    syncUlc();
    connect(a.underlineColor, &QAction::changed, ulcBtn, syncUlc);
    connect(ulcBtn, &QPushButton::clicked, this, [this, ulcBtn]() {
        m_acts->showUnderlineColorMenu(
            ulcBtn->mapToGlobal(QPoint(0, ulcBtn->height())));
    });
    g->addWidget(ulcBtn);

    auto *lsMenu = new QMenu(this);
    for (QAction *la : a.letterSpacing)
        lsMenu->addAction(la);
    lsMenu->addSeparator();
    auto *lsPrec = new LetterSpacingEdit(acts);
    auto *lsPrecAct = new QWidgetAction(lsMenu);
    lsPrecAct->setDefaultWidget(lsPrec);
    lsMenu->addAction(lsPrecAct);
    connect(lsMenu, &QMenu::aboutToShow, acts,
            &TextEditActions::refresh);
    connect(lsMenu, &QMenu::aboutToShow, lsPrec,
            &LetterSpacingEdit::syncFromEditor);
    m_lsBtn = addMenuBtn(g, "textLetterSpacingButton",
                         T("TextLetterSpacing"),
                         fluentIcon("font-space-tracking-in-16-filled",
                                    palette().color(QPalette::Text)),
                         lsMenu);

    auto *caseMenu = new QMenu(this);
    caseMenu->addAction(a.caseUpper);
    caseMenu->addAction(a.caseLower);
    caseMenu->addAction(a.caseSwap);
    m_caseBtn = addMenuBtn(g, "textCaseButton", T("TextCase"),
                           fluentIcon("text-change-case-16-regular",
                                      palette().color(QPalette::Text)),
                           caseMenu);
    auto syncCase = [this]() {
        if (!m_caseBtn)
            return;
        const TextActions &aa = m_acts->actions();
        m_caseBtn->setEnabled(aa.caseUpper && aa.caseUpper->isEnabled());
    };
    connect(a.caseUpper, &QAction::changed, this, syncCase);
    syncCase();
    addBtn(g, a.smallCaps, 18);
    addSep();

    g = newGroup();
    auto *alignMenu = new QMenu(this);
    alignMenu->addAction(a.alignLeft);
    alignMenu->addAction(a.alignCenter);
    alignMenu->addAction(a.alignRight);
    m_alignBtn = addMenuBtn(g, "textAlignButton", T("TextAlign"),
                            fluentIcon("text-align-left-16-regular",
                                       palette().color(QPalette::Text)),
                            alignMenu);
    addBtn(g, a.indentIncrease, 18);
    addBtn(g, a.indentDecrease, 18);

    m_listBtn = new QPushButton(this);
    m_listBtn->setObjectName(QStringLiteral("textListButton"));
    m_listBtn->setToolTip(T("TextList"));
    m_listBtn->setFixedSize(26, 26);
    m_listBtn->setIconSize(QSize(18, 18));
    auto *listMenu = new QMenu(m_listBtn);
    listMenu->addAction(a.listNone);
    listMenu->addSeparator();
    for (QAction *la : a.list)
        listMenu->addAction(la);
    connect(m_listBtn, &QPushButton::clicked, this, [this, listMenu]() {
        listMenu->popup(
            m_listBtn->mapToGlobal(QPoint(0, m_listBtn->height())));
    });
    g->addWidget(m_listBtn);
    const QIcon listIc = fluentIcon("apps-list-20-regular",
                                    palette().color(QPalette::Text));
    m_listBtn->setIcon(listIc);

    auto *wsMenu = new QMenu(this);
    for (QAction *wa : a.wordSpacing)
        wsMenu->addAction(wa);
    wsMenu->addSeparator();
    auto *wsPrec = new WordSpacingEdit(acts);
    auto *wsPrecAct = new QWidgetAction(wsMenu);
    wsPrecAct->setDefaultWidget(wsPrec);
    wsMenu->addAction(wsPrecAct);
    connect(wsMenu, &QMenu::aboutToShow, acts,
            &TextEditActions::refresh);
    connect(wsMenu, &QMenu::aboutToShow, wsPrec,
            &WordSpacingEdit::syncFromEditor);
    m_wsBtn = addMenuBtn(g, "textWordSpacingButton",
                         T("TextWordSpacing"),
                         fluentIcon("font-space-tracking-out-16-filled",
                                    palette().color(QPalette::Text)),
                         wsMenu);

    auto *spacingMenu = new QMenu(this);
    for (QAction *sa : a.spacing)
        spacingMenu->addAction(sa);
    spacingMenu->addSeparator();
    auto *spacingPrec = new LineSpacingEdit(acts);
    auto *precAct = new QWidgetAction(spacingMenu);
    precAct->setDefaultWidget(spacingPrec);
    spacingMenu->addAction(precAct);
    connect(spacingMenu, &QMenu::aboutToShow, acts,
            &TextEditActions::refresh);
    connect(spacingMenu, &QMenu::aboutToShow, spacingPrec,
            &LineSpacingEdit::syncFromEditor);
    m_spacingBtn = addMenuBtn(g, "textSpacingButton", T("TextLineSpacing"),
                              fluentIcon("text-line-spacing-16-regular",
                                         palette().color(QPalette::Text)),
                              spacingMenu);

    auto *vaMenu = new QMenu(this);
    for (QAction *va : a.valign)
        vaMenu->addAction(va);
    m_vaBtn = addMenuBtn(g, "textValignButton", T("TextVerticalAlign"),
                         fluentIcon("align-center-horizontal-20-regular",
                                    palette().color(QPalette::Text)),
                         vaMenu);
    addSep();
    g = newGroup();
    addBtn(g, a.specialChars, 18);

    auto *tableMenu = new QMenu(this);
    tableMenu->addAction(a.tableInsert);
    tableMenu->addSeparator();
    tableMenu->addAction(a.tableRowAbove);
    tableMenu->addAction(a.tableRowBelow);
    tableMenu->addAction(a.tableColLeft);
    tableMenu->addAction(a.tableColRight);
    tableMenu->addSeparator();
    auto *taMenu = new QMenu(this);
    taMenu->setTitle(T("TextAlign"));
    for (QAction *ta : a.tableAlign)
        taMenu->addAction(ta);
    QAction *taSub = tableMenu->addMenu(taMenu);
    auto *tbMenu = new QMenu(this);
    tbMenu->setTitle(T("TextTableBackground"));
    tbMenu->addAction(a.tableBackgroundReset);
    tbMenu->addAction(a.tableBackgroundPick);
    QAction *tbSub = tableMenu->addMenu(tbMenu);
    auto *tboMenu = new QMenu(this);
    tboMenu->setTitle(T("TextTableBorder"));
    tboMenu->addAction(a.tableBorderReset);
    tboMenu->addAction(a.tableBorderPick);
    QAction *tboSub = tableMenu->addMenu(tboMenu);
    tableMenu->addSeparator();
    tableMenu->addAction(a.tableDeleteRow);
    tableMenu->addAction(a.tableDeleteCol);
    tableMenu->addAction(a.tableDelete);
    connect(tableMenu, &QMenu::aboutToShow, acts,
            &TextEditActions::refresh);
    auto syncTableSubs = [this, taSub, tbSub, tboSub]() {
        if (!m_acts)
            return;
        const TextActions &aa = m_acts->actions();
        taSub->setEnabled(!aa.tableAlign.isEmpty() &&
                          aa.tableAlign[0]->isEnabled());
        tbSub->setEnabled(aa.tableBackgroundReset &&
                          aa.tableBackgroundReset->isEnabled());
        tboSub->setEnabled(aa.tableBorderReset &&
                           aa.tableBorderReset->isEnabled());
    };
    if (!a.tableAlign.isEmpty())
        connect(a.tableAlign[0], &QAction::changed, this, syncTableSubs);
    connect(a.tableBackgroundReset, &QAction::changed, this,
            syncTableSubs);
    connect(a.tableBorderReset, &QAction::changed, this, syncTableSubs);
    syncTableSubs();
    m_tableBtn = addMenuBtn(g, "textTableButton", T("TextTable"),
                            fluentIcon("table-20-regular",
                                       palette().color(QPalette::Text)),
                            tableMenu);
    auto syncTable = [this]() {
        if (!m_tableBtn || !m_acts)
            return;
        const QAction *ta = m_acts->actions().tableInsert;
        if (ta)
            m_tableBtn->setEnabled(ta->isEnabled());
    };
    connect(a.tableInsert, &QAction::changed, m_tableBtn, syncTable);
    syncTable();

    auto *insertMenu = new QMenu(this);
    insertMenu->addAction(a.insertDate);
    insertMenu->addAction(a.insertTime);
    insertMenu->addAction(a.insertDateTime);
    m_insertBtn = addMenuBtn(g, "textInsertButton",
                             T("TextInsertTooltip"),
                             fluentIcon("calendar-clock-16-regular",
                                        palette().color(QPalette::Text)),
                             insertMenu);

    auto *scInsert = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_D),
                                   acts->editor());
    scInsert->setContext(Qt::WidgetShortcut);
    connect(scInsert, &QShortcut::activated, this, [this, insertMenu]() {
        if (!isEnabled())
            return;
        QTextEdit *ed = m_acts->editor();
        insertMenu->popup(
            ed->viewport()->mapToGlobal(ed->cursorRect().center()));
    });

    {
        QVector<QLayoutItem *> items;
        while (lay->count() > 0)
            items.append(lay->takeAt(0));
        const int seq[] = {0, 1, 6, 7, 8, 5, 2, 3, 4};
        for (int idx : seq) {
            if (idx >= 0 && idx < items.size())
                lay->addItem(items[idx]);
        }
        lay->invalidate();
    }
}

void EditTextBar::updateFontButton()
{
    syncFontBtn(m_fontBtn, m_acts, font());
}

void EditTextBar::updateHighlightIcon()
{
    syncHlIcon(m_hlBtn, m_acts, palette());
}

void EditTextBar::changeEvent(QEvent *event)
{
    QWidget::changeEvent(event);
    switch (event->type()) {
    case QEvent::StyleChange:
    case QEvent::PaletteChange:
    case QEvent::ThemeChange: {
        m_acts->setThemeTint(palette().color(QPalette::Text), false);
        m_acts->applyThemeIcons();
        m_acts->updateColorIcons();
        updateHighlightIcon();
        updateFontButton();
        const QColor c = palette().color(QPalette::Text);
        const QIcon icList = fluentIcon("apps-list-20-regular", c);
        const QIcon icCase = fluentIcon("text-change-case-16-regular", c);
        const QIcon icAlign = fluentIcon("text-align-left-16-regular", c);
        const QIcon icSpace = fluentIcon("text-line-spacing-16-regular", c);
        const QIcon icInsert = fluentIcon("calendar-clock-16-regular", c);
        const QIcon icTable = fluentIcon("table-20-regular", c);
        const QIcon icWs = fluentIcon("font-space-tracking-out-16-filled", c);
        const QIcon icLs =
            fluentIcon("font-space-tracking-in-16-filled", c);
        const QIcon icVa =
            fluentIcon("align-center-horizontal-20-regular", c);
        if (m_listBtn)
            m_listBtn->setIcon(icList);
        if (m_caseBtn)
            m_caseBtn->setIcon(icCase);
        if (m_alignBtn)
            m_alignBtn->setIcon(icAlign);
        if (m_spacingBtn)
            m_spacingBtn->setIcon(icSpace);
        if (m_insertBtn)
            m_insertBtn->setIcon(icInsert);
        if (m_tableBtn)
            m_tableBtn->setIcon(icTable);
        if (m_wsBtn)
            m_wsBtn->setIcon(icWs);
        if (m_lsBtn)
            m_lsBtn->setIcon(icLs);
        if (m_vaBtn)
            m_vaBtn->setIcon(icVa);
        break;
    }
    default:
        break;
    }
}

void EditTextBar::resizeEvent(QResizeEvent *event)
{
    QWidget::resizeEvent(event);
    const int want = heightForWidth(width());
    if (want > 0 && maximumHeight() != want)
        setMaximumHeight(want);
}
