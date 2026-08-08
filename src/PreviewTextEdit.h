// PreviewTextEdit.h
#pragma once
#include <QPlainTextEdit>
#include <QMouseEvent>

class PreviewTextEdit : public QPlainTextEdit {
    Q_OBJECT
public:
    using QPlainTextEdit::QPlainTextEdit;

signals:
    void doubleClicked(int line);

protected:
    void mouseDoubleClickEvent(QMouseEvent* event) override {
        QTextCursor cursor = cursorForPosition(event->pos());
        int line = cursor.blockNumber() + 1;
        emit doubleClicked(line);
        QPlainTextEdit::mouseDoubleClickEvent(event);
    }
};
