// A projector (audience) or stage screen: frameless full screen on its display, or a normal
// window for testing. Navigation keys are forwarded to the control window.
#pragma once

#include "core/Common.h"

#include <QWidget>

class MediaEngine;
class SlideView;
class StageView;

class OutputWindow : public QWidget {
    Q_OBJECT
public:
    enum Kind { Audience, Stage };
    OutputWindow(Kind kind, const QString &id, MediaEngine *engine);

    Kind kind() const { return kind_; }
    QString id() const { return id_; }
    QString target;        // display key it was opened on ("window" or the screen's name)
    bool closingByApp = false;
    bool onDisplay = false;  // full screen on a display (not a test window): kept there whatever else happens
    void keepShowing();      // back to full screen and redrawn, if Windows minimized or hid it

    SlideView *slideView() const { return slide_; }
    StageView *stageView() const { return stage_; }

signals:
    void nav(const QString &dir);
    void closedByUser();

protected:
    void keyPressEvent(QKeyEvent *e) override;
    void closeEvent(QCloseEvent *e) override;
    void resizeEvent(QResizeEvent *) override;
    void changeEvent(QEvent *e) override;

private:
    Kind kind_;
    QString id_;
    SlideView *slide_ = nullptr;
    StageView *stage_ = nullptr;
};

// Big number shown on every display for three seconds (Screen Configuration → Identify)
class IdentifyOverlay : public QWidget {
public:
    IdentifyOverlay(int number, const QString &size, const QString &names);

protected:
    void paintEvent(QPaintEvent *) override;

private:
    int number_;
    QString size_, names_;
};
