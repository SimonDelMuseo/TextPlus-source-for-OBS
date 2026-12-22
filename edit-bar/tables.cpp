#include "edit-bar.hpp"

#include <obs-module.h>

#include <QColor>
#include <QColorDialog>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QLabel>
#include <QSpinBox>
#include <QTextCharFormat>
#include <QTextCursor>
#include <QTextBlock>
#include <QTextDocument>
#include <QTextFragment>
#include <QTextTable>
#include <QVector>

static void fill_table_background(QTextTable *t, const QBrush &bg)
{
    for (int r = 0; r < t->rows(); ++r) {
        for (int cc = 0; cc < t->columns(); ++cc) {
            QTextTableCell cell = t->cellAt(r, cc);
            QTextTableCellFormat cf = cell.format().toTableCellFormat();
            cf.setBackground(bg);
            cell.setFormat(cf);
        }
    }
}

static QBrush table_background(const QTextTable *t)
{
    for (int r = 0; r < t->rows(); ++r) {
        for (int cc = 0; cc < t->columns(); ++cc) {
            const QBrush b = t->cellAt(r, cc).format().background();
            if (b.style() == Qt::SolidPattern)
                return b;
        }
    }
    return QBrush(Qt::NoBrush);
}

static QColor default_border(const QTextCharFormat &cf,
                                 const QColor &tint)
{
    const QBrush fg = cf.foreground();
    if (fg.style() == Qt::SolidPattern && fg.color().isValid())
        return fg.color();
    return tint;
}

static void clear_text_background(QTextDocument *doc, QTextTable *t,
                                      const QColor &match)
{
    if (!doc || !match.isValid())
        return;
    QVector<QPair<int, int>> ranges;
    for (int r = 0; r < t->rows(); ++r) {
        for (int cc = 0; cc < t->columns(); ++cc) {
            const QTextTableCell cell = t->cellAt(r, cc);
            const int cellEnd = cell.lastPosition();
            for (QTextBlock b = cell.firstCursorPosition().block();
                 b.isValid() && b.position() < cellEnd; b = b.next()) {
                for (QTextBlock::iterator it = b.begin(); !it.atEnd();
                     ++it) {
                    const QTextFragment f = it.fragment();
                    if (!f.isValid())
                        continue;
                    const QBrush bg = f.charFormat().background();
                    if (bg.style() == Qt::SolidPattern &&
                        bg.color() == match)
                        ranges.append(
                            qMakePair(f.position(), f.length()));
                }
            }
        }
    }
    if (ranges.isEmpty())
        return;
    QTextCursor c(doc);
    c.beginEditBlock();
    QTextCharFormat clear;
    clear.setBackground(QBrush(Qt::NoBrush));
    for (const QPair<int, int> &rg : std::as_const(ranges)) {
        c.setPosition(rg.first);
        c.setPosition(rg.first + rg.second, QTextCursor::KeepAnchor);
        c.mergeCharFormat(clear);
    }
    c.endEditBlock();
}

class InsertTableDialog : public QDialog
{
public:
    InsertTableDialog(int rows, int cols, QWidget *parent = nullptr)
        : QDialog(parent)
    {
        setWindowTitle(T("TextTableTitle"));
        setWindowFlag(Qt::WindowContextHelpButtonHint, false);
        setWindowFlag(Qt::WindowMaximizeButtonHint, false);
        auto *lay = new QFormLayout(this);
        lay->setContentsMargins(12, 12, 12, 12);
        lay->setSpacing(8);

        m_rows = new QSpinBox(this);
        m_rows->setRange(1, 99);
        m_rows->setValue(rows);
        m_rows->setToolTip(T("TextTableRows"));
        m_cols = new QSpinBox(this);
        m_cols->setRange(1, 99);
        m_cols->setValue(cols);
        m_cols->setToolTip(T("TextTableColumns"));
        lay->addRow(T("TextTableRows"), m_rows);
        lay->addRow(T("TextTableColumns"), m_cols);

        auto *buttons = new QDialogButtonBox(
            QDialogButtonBox::Ok | QDialogButtonBox::Cancel, this);
        buttons->button(QDialogButtonBox::Ok)
            ->setText(T("TextTableOk"));
        buttons->button(QDialogButtonBox::Cancel)
            ->setText(T("TextTableCancel"));
        buttons->button(QDialogButtonBox::Ok)->setDefault(true);
        connect(buttons, &QDialogButtonBox::accepted, this,
                &QDialog::accept);
        connect(buttons, &QDialogButtonBox::rejected, this,
                &QDialog::reject);
        lay->addRow(buttons);
    }
    int rows() const { return m_rows->value(); }
    int columns() const { return m_cols->value(); }

private:
    QSpinBox *m_rows = nullptr;
    QSpinBox *m_cols = nullptr;
};

void TextEditActions::showInsertTableDialog()
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    InsertTableDialog dlg(m_tableRows, m_tableCols, m_editor);
    if (dlg.exec() != QDialog::Accepted)
        return;
    m_tableRows = dlg.rows();
    m_tableCols = dlg.columns();
    insertTable(m_tableRows, m_tableCols);
}

void TextEditActions::insertTable(int rows, int cols)
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    rows = qBound(1, rows, 99);
    cols = qBound(1, cols, 99);

    QTextTableFormat tf;
    tf.setBorder(1.0);
    tf.setBorderBrush(default_border(
        m_editor->textCursor().charFormat(), currentTint()));
    tf.setCellPadding(4.0);
    tf.setCellSpacing(0.0);

    QTextCursor c = m_editor->textCursor();
    c.beginEditBlock();
    QTextTable *t = c.insertTable(rows, cols, tf);
    if (t) {
        const QTextCursor first(t->cellAt(0, 0).firstCursorPosition());
        m_editor->setTextCursor(first);
    }
    c.endEditBlock();
    refresh();
    blog(LOG_DEBUG, "[Text+][tabla] insert: %dx%d", rows, cols);
}

void TextEditActions::insertTableRow(bool below)
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    QTextTable *t = m_editor->textCursor().currentTable();
    if (!t)
        return;
    const QTextTableCell cell = t->cellAt(m_editor->textCursor());
    if (!cell.isValid())
        return;
    const int col = cell.column();
    const int pos = below ? cell.row() + 1 : cell.row();

    QTextCursor c = m_editor->textCursor();
    c.beginEditBlock();
    t->insertRows(pos, 1);
    const QBrush nbg = table_background(t);
    if (nbg.style() == Qt::SolidPattern)
        fill_table_background(t, nbg);
    const QTextTableCell nc = t->cellAt(pos, col);
    if (nc.isValid())
        m_editor->setTextCursor(QTextCursor(nc.firstCursorPosition()));
    c.endEditBlock();
    refresh();
}

void TextEditActions::insertTableColumn(bool right)
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    QTextTable *t = m_editor->textCursor().currentTable();
    if (!t)
        return;
    const QTextTableCell cell = t->cellAt(m_editor->textCursor());
    if (!cell.isValid())
        return;
    const int row = cell.row();
    const int pos = right ? cell.column() + 1 : cell.column();

    QTextCursor c = m_editor->textCursor();
    c.beginEditBlock();
    t->insertColumns(pos, 1);
    const QBrush nbg = table_background(t);
    if (nbg.style() == Qt::SolidPattern)
        fill_table_background(t, nbg);
    const QTextTableCell nc = t->cellAt(row, pos);
    if (nc.isValid())
        m_editor->setTextCursor(QTextCursor(nc.firstCursorPosition()));
    c.endEditBlock();
    refresh();
}

void TextEditActions::deleteTableRow()
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    QTextTable *t = m_editor->textCursor().currentTable();
    if (!t || t->rows() <= 1)
        return;
    const QTextTableCell cell = t->cellAt(m_editor->textCursor());
    if (!cell.isValid())
        return;
    const int row = cell.row();
    const int col = qMin(cell.column(), t->columns() - 1);

    QTextCursor c = m_editor->textCursor();
    c.beginEditBlock();
    t->removeRows(row, 1);
    const QTextTableCell nc =
        t->cellAt(qMin(row, t->rows() - 1), col);
    if (nc.isValid())
        m_editor->setTextCursor(QTextCursor(nc.firstCursorPosition()));
    c.endEditBlock();
    refresh();
}

void TextEditActions::deleteTableColumn()
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    QTextTable *t = m_editor->textCursor().currentTable();
    if (!t || t->columns() <= 1)
        return;
    const QTextTableCell cell = t->cellAt(m_editor->textCursor());
    if (!cell.isValid())
        return;
    const int row = qMin(cell.row(), t->rows() - 1);
    const int col = cell.column();

    QTextCursor c = m_editor->textCursor();
    c.beginEditBlock();
    t->removeColumns(col, 1);
    const QTextTableCell nc = t->cellAt(row, qMin(col, t->columns() - 1));
    if (nc.isValid())
        m_editor->setTextCursor(QTextCursor(nc.firstCursorPosition()));
    c.endEditBlock();
    refresh();
}

void TextEditActions::deleteTable()
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    QTextTable *t = m_editor->textCursor().currentTable();
    if (!t)
        return;
    const int pos = t->firstPosition();

    QTextCursor c = m_editor->textCursor();
    c.beginEditBlock();
    t->removeRows(0, t->rows());
    c.endEditBlock();

    QTextCursor land(m_editor->document());
    land.setPosition(qBound(0, pos, int(
                             m_editor->document()->characterCount() - 1)));
    m_editor->setTextCursor(land);
    refresh();
}

void TextEditActions::applyTableAlign(int mode)
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    QTextTable *t = m_editor->textCursor().currentTable();
    if (!t)
        return;
    QTextTableFormat tf = t->format();
    tf.setAlignment(mode == 1 ? Qt::AlignHCenter
                   : mode == 2 ? Qt::AlignRight
                               : Qt::AlignLeft);
    QTextCursor c = m_editor->textCursor();
    c.beginEditBlock();
    t->setFormat(tf);
    c.endEditBlock();
    refresh();
}

void TextEditActions::applyTableBackground(const QColor &color)
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    QTextTable *t = m_editor->textCursor().currentTable();
    if (!t)
        return;
    const QBrush old = table_background(t);
    QTextCursor c = m_editor->textCursor();
    c.beginEditBlock();
    if (old.style() == Qt::SolidPattern)
        clear_text_background(m_editor->document(), t, old.color());
    fill_table_background(t, color.isValid() ? QBrush(color)
                                                 : QBrush(Qt::NoBrush));
    c.endEditBlock();
    refresh();
}

void TextEditActions::editTableBackground()
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    QTextTable *t = m_editor->textCursor().currentTable();
    if (!t)
        return;

    QColorDialog::ColorDialogOptions options;
    options |= QColorDialog::ShowAlphaChannel;
#ifdef __linux__
    options |= QColorDialog::DontUseNativeDialog;
#endif
    QColor initial(255, 255, 255, 255);
    const QBrush cur = table_background(t);
    if (cur.style() == Qt::SolidPattern && cur.color().isValid())
        initial = cur.color();
    if (initial.alpha() == 0)
        initial.setAlpha(255);

    const QColor c = QColorDialog::getColor(
        initial, m_editor, T("TextTableBackground"), options);
    if (!c.isValid())
        return;
    applyTableBackground(c.alpha() == 0 ? QColor() : c);
}

void TextEditActions::applyTableBorder(const QColor &color)
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    QTextTable *t = m_editor->textCursor().currentTable();
    if (!t)
        return;
    QTextTableFormat tf = t->format();
    tf.setBorderBrush(color.isValid()
                          ? QColor(color)
                          : default_border(
                                m_editor->textCursor().charFormat(),
                                currentTint()));
    if (tf.border() <= 0.0)
        tf.setBorder(1.0);
    QTextCursor c = m_editor->textCursor();
    c.beginEditBlock();
    t->setFormat(tf);
    c.endEditBlock();
    refresh();
}

void TextEditActions::editTableBorder()
{
    if (!m_editor || m_editor->isReadOnly())
        return;
    QTextTable *t = m_editor->textCursor().currentTable();
    if (!t)
        return;

    QColorDialog::ColorDialogOptions options;
    options |= QColorDialog::ShowAlphaChannel;
#ifdef __linux__
    options |= QColorDialog::DontUseNativeDialog;
#endif
    QColor initial = t->format().borderBrush().color();
    if (!initial.isValid())
        initial = default_border(m_editor->textCursor().charFormat(),
                                     currentTint());
    if (initial.alpha() == 0)
        initial.setAlpha(255);

    const QColor c = QColorDialog::getColor(
        initial, m_editor, T("TextTableBorder"), options);
    if (!c.isValid())
        return;
    applyTableBorder(c.alpha() == 0 ? QColor() : c);
}
