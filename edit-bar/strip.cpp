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

TextMenuStrip::TextMenuStrip(TextEditActions *acts, QWidget *parent)
    : QWidget(parent)
    , m_acts(acts)
{
    const TextActions &a = acts->actions();

    setObjectName(QStringLiteral("textMenuStrip"));
    setStyleSheet(QStringLiteral("#textMenuStrip { padding-right: 0px; }"));
    auto *root = new QVBoxLayout(this);
    root->setContentsMargins(6, 4, 6, 6);
    root->setSpacing(4);

    auto addBtn = [this](QHBoxLayout *row, QAction *act, int iconPx) {
        auto *b = new QPushButton(this);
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
        row->addWidget(b);
    };

    auto addMenuBtn = [this](QHBoxLayout *row, const char *objName,
                             const QString &tip, const QIcon &icon,
                             QMenu *menu) -> QPushButton * {
        auto *b = new QPushButton(this);
        b->setObjectName(QString::fromUtf8(objName));
        b->setToolTip(tip);
        b->setFixedSize(26, 26);
        b->setIconSize(QSize(18, 18));
        b->setIcon(icon);
        connect(b, &QPushButton::clicked, b, [b, menu]() {
            menu->popup(b->mapToGlobal(QPoint(0, b->height())));
        });
        row->addWidget(b);
        return b;
    };

    auto addLabel = [this](QHBoxLayout *row, const char *key) {
        auto *lbl = new QLabel(T(key), this);
        row->addWidget(lbl, 0, Qt::AlignVCenter);
        row->addStretch(1);
    };

    auto *row1 = new QHBoxLayout;
    row1->setSpacing(0);
    root->addLayout(row1);
    row1->addStretch(1);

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
    connect(m_fontBtn, &QPushButton::clicked, this,
            [this, fontMenu]() {
                fontMenu->popup(m_fontBtn->mapToGlobal(
                    QPoint(0, m_fontBtn->height())));
            });
    connect(fontMenu, &QMenu::aboutToShow, m_acts,
            &TextEditActions::refresh);
    connect(a.moreFonts, &QAction::changed, this, [this]() {
        if (m_fontBtn)
            m_fontBtn->setEnabled(
                m_acts->actions().moreFonts->isEnabled());
    });
    row1->addWidget(m_fontBtn);
    updateFontButton();
    m_fontBtn->setEnabled(a.moreFonts->isEnabled());
    row1->addWidget(new FontSizeGroup(acts, this));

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
    row1->addWidget(m_tcBtn);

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
    row1->addWidget(m_gradientBtn);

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
    row1->addWidget(m_strokeBtn);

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
    row1->addWidget(m_hlBtn);
    updateHighlightIcon();

    connect(m_acts->editor(), &QTextEdit::currentCharFormatChanged,
            this, [this](const QTextCharFormat &) {
                updateFontButton();
                updateHighlightIcon();
            });

    auto *row2 = new QHBoxLayout;
    row2->setSpacing(0);
    addLabel(row2, "TextStyle");
    addBtn(row2, a.styleRegular, 18);
    addBtn(row2, a.bold, 18);
    addBtn(row2, a.italic, 18);
    addBtn(row2, a.strike, 18);
    addBtn(row2, a.underline, 18);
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
    row2->addWidget(ulcBtn);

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
    addMenuBtn(row2, "textLetterSpacingButton", T("TextLetterSpacing"),
               fluentIcon("font-space-tracking-in-16-filled",
                          palette().color(QPalette::Text)),
               lsMenu);

    auto *caseMenu = new QMenu(this);
    caseMenu->addAction(a.caseUpper);
    caseMenu->addAction(a.caseLower);
    caseMenu->addAction(a.caseSwap);
    QPushButton *caseBtn =
        addMenuBtn(row2, "textCaseButton", T("TextCase"),
                   fluentIcon("text-change-case-16-regular",
                              palette().color(QPalette::Text)),
                   caseMenu);
    auto syncCase = [caseBtn, acts]() {
        const TextActions &aa = acts->actions();
        if (caseBtn)
            caseBtn->setEnabled(
                aa.caseUpper && aa.caseUpper->isEnabled());
    };
    connect(a.caseUpper, &QAction::changed, this, syncCase);
    syncCase();
    addBtn(row2, a.smallCaps, 18);
    root->addLayout(row2);

    auto *row3 = new QHBoxLayout;
    row3->setSpacing(0);
    addLabel(row3, "TextParagraph");
    auto *alignMenu = new QMenu(this);
    alignMenu->addAction(a.alignLeft);
    alignMenu->addAction(a.alignCenter);
    alignMenu->addAction(a.alignRight);
    addMenuBtn(row3, "textAlignButton", T("TextAlign"),
               fluentIcon("text-align-left-16-regular",
                          palette().color(QPalette::Text)),
               alignMenu);
    addBtn(row3, a.indentIncrease, 18);
    addBtn(row3, a.indentDecrease, 18);
    auto *listMenu = new QMenu(this);
    listMenu->addAction(a.listNone);
    listMenu->addSeparator();
    for (QAction *la : a.list)
        listMenu->addAction(la);
    addMenuBtn(row3, "textListButton", T("TextList"),
               fluentIcon("apps-list-20-regular",
                          palette().color(QPalette::Text)),
               listMenu);
    auto *wsMenu = new QMenu(this);
    for (QAction *wa : a.wordSpacing)
        wsMenu->addAction(wa);
    wsMenu->addSeparator();
    auto *wsPrec = new WordSpacingEdit(acts);
    auto *wsPrecAct = new QWidgetAction(wsMenu);
    wsPrecAct->setDefaultWidget(wsPrec);
    wsMenu->addAction(wsPrecAct);
    connect(wsMenu, &QMenu::aboutToShow, m_acts,
            &TextEditActions::refresh);
    connect(wsMenu, &QMenu::aboutToShow, wsPrec,
            &WordSpacingEdit::syncFromEditor);
    addMenuBtn(row3, "textWordSpacingButton", T("TextWordSpacing"),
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
    addMenuBtn(row3, "textSpacingButton", T("TextLineSpacing"),
               fluentIcon("text-line-spacing-16-regular",
                          palette().color(QPalette::Text)),
               spacingMenu);
    auto *vaMenu = new QMenu(this);
    for (QAction *va : a.valign)
        vaMenu->addAction(va);
    addMenuBtn(row3, "textValignButton", T("TextVerticalAlign"),
               fluentIcon("align-center-horizontal-20-regular",
                          palette().color(QPalette::Text)),
               vaMenu);
    root->addLayout(row3);

    auto *row4 = new QHBoxLayout;
    row4->setSpacing(0);
    addLabel(row4, "TextInsert");
    addBtn(row4, a.specialChars, 18);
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
    connect(tableMenu, &QMenu::aboutToShow, m_acts,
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
    QPushButton *tableBtn =
        addMenuBtn(row4, "textTableButton", T("TextTable"),
                   fluentIcon("table-20-regular",
                              palette().color(QPalette::Text)),
                   tableMenu);
    auto syncTable = [tableBtn, acts]() {
        if (!tableBtn)
            return;
        const QAction *ta = acts->actions().tableInsert;
        if (ta)
            tableBtn->setEnabled(ta->isEnabled());
    };
    connect(a.tableInsert, &QAction::changed, tableBtn, syncTable);
    syncTable();

    auto *insertMenu = new QMenu(this);
    insertMenu->addAction(a.insertDate);
    insertMenu->addAction(a.insertTime);
    insertMenu->addAction(a.insertDateTime);
    addMenuBtn(row4, "textInsertButton", T("TextInsertTooltip"),
               fluentIcon("calendar-clock-16-regular",
                          palette().color(QPalette::Text)),
               insertMenu);
    root->addLayout(row4);
}

void TextMenuStrip::updateFontButton()
{
    syncFontBtn(m_fontBtn, m_acts, font());
}

void TextMenuStrip::updateHighlightIcon()
{
    syncHlIcon(m_hlBtn, m_acts, palette());
}
