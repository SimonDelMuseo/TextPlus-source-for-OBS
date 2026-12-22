#pragma once

#include <QDialog>

class QButtonGroup;
class QCloseEvent;
class QEvent;
class QHBoxLayout;
class QListWidget;
class QStackedWidget;
class QTextEdit;

class SpecialCharsDialog : public QDialog
{
public:
    explicit SpecialCharsDialog(QTextEdit *editor,
                                QWidget *parent = nullptr);

protected:
    void closeEvent(QCloseEvent *event) override;
    void changeEvent(QEvent *event) override;
    bool eventFilter(QObject *watched, QEvent *event) override;

private:
    void addPage(const QString &label, const char *const *chars,
                 int count, const QString &fontFamily, int pixelSize);
    void updateTabIcons();

    QTextEdit *m_editor = nullptr;
    QHBoxLayout *m_row = nullptr;
    QButtonGroup *m_group = nullptr;
    QStackedWidget *m_stack = nullptr;
};
