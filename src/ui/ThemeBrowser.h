// Toolbar ▸ Theme: browse themes and their layouts, apply one to the open item (or one slide),
// pick the default layout for songs, Bible and presentations, and manage themes.
#pragma once

#include "core/Common.h"

#include <QFrame>

class ControlWindow;
class QComboBox;
class QLabel;
class QListWidget;
class QPushButton;

class ThemeBrowser : public QFrame {
    Q_OBJECT
public:
    ThemeBrowser(ControlWindow *w);
    void setTarget(int slide) { slide_ = slide; }
    void render();

protected:
    void keyPressEvent(QKeyEvent *e) override;

private:
    void layoutMenu(const QString &ref, const QPoint &pos);
    void themeMenu(const QString &themeId, const QPoint &pos);
    void addTheme();
    QIcon thumb(const Json &theme, const QString &kind);

    ControlWindow *w_;
    QString theme_, folder_;
    int slide_ = -1;
    QLabel *title_, *target_;
    QPushButton *back_, *add_, *useDefault_;
    QComboBox *defs_[3];
    QListWidget *grid_;
};
