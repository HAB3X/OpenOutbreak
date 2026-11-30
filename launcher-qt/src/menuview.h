// Pages of a game's PC menus drawn as a settings form: a heading, a choice (a check box for Off/On, else a list), a slider,
// an action (a button) or a key binding (two key buttons) per row; what a row does is shown under the form when the pointer
// is over it. Every change is the game's own (--menu-set, --menu-bind) and saved at once.
#pragma once

#include "programs.h"

#include <QPushButton>
#include <QSet>
#include <QStringList>
#include <QWidget>

class QLabel;
class QVBoxLayout;

// A button that takes the next key or mouse button pressed as its binding (Escape cancels)
class KeyButton : public QPushButton
{
    Q_OBJECT

public:
    KeyButton(const QString& key, QWidget* parent = nullptr);

signals:
    void Chosen(const QString& name);

protected:
    void keyPressEvent(QKeyEvent* event) override;
    void mousePressEvent(QMouseEvent* event) override;
    void focusOutEvent(QFocusEvent* event) override;

private:
    void StartCapture();
    void StopCapture();

    QString m_key;
    bool m_capturing = false;
};

class MenuView : public QWidget
{
    Q_OBJECT

public:
    // The rows of `pages` (their titles, in order), less those labelled in `hidden`
    MenuView(GameMenu* menu, const QStringList& pages, const QSet<QString>& hidden, QWidget* parent = nullptr);

    // Drawn again from the menu as it is now
    void Rebuild();
    void SetMenu(GameMenu* menu);

signals:
    // A setting was changed: the menu was read again, and every view of it should be drawn again
    void Changed();
    void Problem(const QString& message);

protected:
    bool eventFilter(QObject* watched, QEvent* event) override;

private:
    void AddRow(QVBoxLayout* rows, const QString& page, const MenuRow& row);
    void Set(const QString& page, const QString& row, int value);
    void Bind(int action, int slot, const QString& key);
    void Describe(QWidget* widget, const MenuRow& row);

    GameMenu* m_menu;
    QStringList m_pages;
    QSet<QString> m_hidden;
    QWidget* m_form = nullptr;
    QLabel* m_description = nullptr;
};
