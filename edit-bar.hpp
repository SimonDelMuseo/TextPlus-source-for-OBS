#pragma once

#include <QColor>
#include <QGradient>
#include <QList>
#include <QMenu>
#include <QObject>
#include <QPair>
#include <QPointer>
#include <QString>
#include <QWidget>

class QAction;
class QEvent;
class QLineEdit;
class QResizeEvent;
class QPushButton;
class QTextEdit;
class SpecialCharsDialog;
class QStyleOptionMenuItem;
class QToolButton;
class QTimer;

class FontMenu : public QMenu
{
public:
    using QMenu::QMenu;

protected:
    void initStyleOption(QStyleOptionMenuItem *option,
                         const QAction *action) const override;
};

struct TextActions {
    QAction *undo = nullptr;
    QAction *redo = nullptr;
    QAction *cut = nullptr;
    QAction *copy = nullptr;
    QAction *paste = nullptr;
    QAction *pastePlain = nullptr;
    QAction *selectAll = nullptr;
    QList<QAction *> fonts;
    QAction *moreFonts = nullptr;
    QAction *styleRegular = nullptr;
    QAction *bold = nullptr;
    QAction *italic = nullptr;
    QAction *underline = nullptr;
    QAction *strike = nullptr;
    QAction *smallCaps = nullptr;
    QAction *underlineColor = nullptr;
    QAction *caseUpper = nullptr;
    QAction *caseLower = nullptr;
    QAction *caseSwap = nullptr;
    QAction *textColor = nullptr;
    QAction *highlight = nullptr;
    QAction *gradient = nullptr;
    QAction *stroke = nullptr;
    QAction *alignLeft = nullptr;
    QAction *alignCenter = nullptr;
    QAction *alignRight = nullptr;
    QList<QAction *> list;
    QAction *listNone = nullptr;
    QAction *indentIncrease = nullptr;
    QAction *indentDecrease = nullptr;
    QList<QAction *> spacing;
    QList<QAction *> valign;
    QList<QAction *> wordSpacing;
    QList<QAction *> letterSpacing;
    QAction *insertDate = nullptr;
    QAction *insertTime = nullptr;
    QAction *insertDateTime = nullptr;
    QAction *clearFormat = nullptr;
    QAction *specialChars = nullptr;
    QAction *tableInsert = nullptr;
    QAction *tableRowAbove = nullptr;
    QAction *tableRowBelow = nullptr;
    QAction *tableColLeft = nullptr;
    QAction *tableColRight = nullptr;
    QAction *tableDeleteRow = nullptr;
    QAction *tableDeleteCol = nullptr;
    QAction *tableDelete = nullptr;
    QList<QAction *> tableAlign;
    QAction *tableBackgroundReset = nullptr;
    QAction *tableBackgroundPick = nullptr;
    QAction *tableBorderReset = nullptr;
    QAction *tableBorderPick = nullptr;
};

class TextEditActions : public QObject
{
public:
    explicit TextEditActions(QTextEdit *editor, QObject *parent = nullptr);
    const TextActions &actions() const { return m_a; }
    QTextEdit *editor() const { return m_editor; }

    void refresh();
    void updateColorIcons();
    void showTextColorMenu(const QPoint &pos);
    void showHighlightMenu(const QPoint &pos);
    void showGradientMenu(const QPoint &pos);
    void toggleGradient();
    void toggleStroke();
    QPair<qreal, QColor> currentStroke() const;
    void applyStroke(qreal px, const QColor &color);
    void clearStroke();
    void showStrokeMenu(const QPoint &pos);
    void editTextColor();
    void editHighlightColor();
    void applyThemeIcons();
    void setThemeTint(const QColor &tint, bool repaint = true);

    void applyFontSize(int pt);
    int currentFontSize() const;
    void applyLineSpacing(double mult);
    double currentLineSpacing() const;
    void applyVerticalAlign(int mode);

    void applyWordSpacing(qreal px);
    qreal currentWordSpacing() const;
    void applyLetterSpacing(qreal px);
    qreal currentLetterSpacing() const;

    void showInsertTableDialog();
    void insertTable(int rows, int cols);
    void insertTableRow(bool below);
    void insertTableColumn(bool right);
    void deleteTableRow();
    void deleteTableColumn();
    void deleteTable();
    void applyTableAlign(int mode);
    void applyTableBackground(const QColor &color);
    void editTableBackground();
    void applyTableBorder(const QColor &color);
    void editTableBorder();
    void showUnderlineColorMenu(const QPoint &pos);
    void editUnderlineColor();
    void updateUnderlineColorIcon();

private:
    void build();
    void registerThemeIcon(QAction *action, const char *themeName);
    void requestRefresh();
    QTimer *m_refreshTimer = nullptr;
    QColor m_iconTint;
    QColor m_iconFill;
    QColor m_ulcTint;
    QColor m_ulcFill;
    enum Glyph {
        GIndentMore, GIndentLess, GBold, GItalic, GUnderline, GStrike,
        GRegular, GAlignLeft, GAlignCenter, GAlignRight,
        GInsert, GPastePlain, GListNone, GSpecialChars, GClearFormat,
        GHighlightNone, GUndo, GRedo, GCut, GCopy, GPaste, GSelectAll,
        GSmallCaps, GGradient, GStroke
    };
    void buildPaintedIcons();
    QColor currentTint() const;
    void showSpecialChars();
    void applyGradient();
    void ensureGradientDefaults(const QBrush &fg);

    QTextEdit *m_editor = nullptr;
    TextActions m_a;
    QList<QPair<QAction *, QString>> m_themeIcons;
    QList<QPair<QAction *, Glyph>> m_paintedIcons;
    QColor m_themeTint;
    SpecialCharsDialog *m_specialDlg = nullptr;
    QGradientStops m_gradStops;
    int m_gradType = 0;
    QPointer<QMenu> m_gradMenu;
    QPointer<QMenu> m_strokeMenu;
    qreal m_strokeWidth = 3.0;
    QColor m_strokeColor = Qt::black;
    int m_tableRows = 3;
    int m_tableCols = 3;
};

class FontSizeGroup : public QWidget
{
public:
    explicit FontSizeGroup(TextEditActions *acts,
                           QWidget *parent = nullptr);
    void syncFromEditor();
protected:
    void changeEvent(QEvent *event) override;

private:
    TextEditActions *m_acts = nullptr;
    QLineEdit *m_edit = nullptr;
    QPushButton *m_minus = nullptr;
    QPushButton *m_plus = nullptr;
    QTimer *m_syncTimer = nullptr;
};

class EditTextBar : public QWidget
{
public:
    explicit EditTextBar(TextEditActions *acts, QWidget *parent = nullptr);
protected:
    void changeEvent(QEvent *event) override;
    void resizeEvent(QResizeEvent *event) override;

private:
    TextEditActions *m_acts = nullptr;
    QPushButton *m_listBtn = nullptr;
    QPushButton *m_hlBtn = nullptr;
    QPushButton *m_tcBtn = nullptr;
    QPushButton *m_gradientBtn = nullptr;
    QPushButton *m_strokeBtn = nullptr;
    QPushButton *m_caseBtn = nullptr;
    QPushButton *m_lsBtn = nullptr;
    QPushButton *m_alignBtn = nullptr;
    QPushButton *m_spacingBtn = nullptr;
    QPushButton *m_vaBtn = nullptr;
    QPushButton *m_wsBtn = nullptr;
    QPushButton *m_insertBtn = nullptr;
    QPushButton *m_tableBtn = nullptr;
    QPushButton *m_fontBtn = nullptr;
    FontSizeGroup *m_fontSizeGroup = nullptr;
    void updateHighlightIcon();
    void updateFontButton();
};

class TextMenuStrip : public QWidget
{
public:
    explicit TextMenuStrip(TextEditActions *acts, QWidget *parent = nullptr);

private:
    TextEditActions *m_acts = nullptr;
    QPushButton *m_fontBtn = nullptr;
    QPushButton *m_hlBtn = nullptr;
    QPushButton *m_tcBtn = nullptr;
    QPushButton *m_gradientBtn = nullptr;
    QPushButton *m_strokeBtn = nullptr;
    void updateFontButton();
    void updateHighlightIcon();
};
