// Stage display (confidence monitor): current and next slide, notes, clock, stage timer and operator
// messages, in one of the built-in layouts (standard, slides, lyrics, speaker) or a custom layout.
#pragma once

#include "core/Common.h"

#include <QTimer>
#include <QWidget>

class MediaEngine;
class SlideView;

class StageView : public QWidget {
    Q_OBJECT
public:
    explicit StageView(MediaEngine *engine, QWidget *parent = nullptr);

    void setSettings(const Json &s);
    void setLive(const Json &live);      // payload sent to the projector (text, nextText, notes, label, position, …)
    // { layout, custom, timer, timerName, message: {text, on, flash}, screenName }
    void setStage(const Json &stage);
    // Sample content for the layout editor's preview
    void setSample(bool on) { sample_ = on; update(); }

    // Built-in layouts: id -> English name
    static const std::vector<std::pair<QString, QString>> &builtinLayouts();

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;

private:
    void relayout();
    QString layoutName() const;
    QRectF placeSlide(SlideView *v, const QRectF &r);

    MediaEngine *engine_;
    Json settings_ = Json::object(), live_ = Json::object(), stage_ = Json::object();
    SlideView *curView_ = nullptr, *nextView_ = nullptr;
    QTimer tick_;
    bool sample_ = false;
};
