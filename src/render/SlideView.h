// A live picture of the output: background, media layer, slide text (cross-faded) and black screen.
// Used by the projector windows, the Live preview in the control window and the stage display.
#pragma once

#include "core/Common.h"

#include <QElapsedTimer>
#include <QImage>
#include <QTimer>
#include <QWidget>

class MediaEngine;

class SlideView : public QWidget {
    Q_OBJECT
public:
    // engine: where the live media and background video come from (null for still previews)
    explicit SlideView(MediaEngine *engine, QWidget *parent = nullptr);

    void setSettings(const Json &settings);
    const Json &settings() const { return settings_; }
    // payload = { text, parts, reference, theme, … , black, hideText } (or null to clear)
    void showPayload(const Json &payload);
    // No fades (stage display pictures)
    void setInstant(bool on) { instant_ = on; }
    // Media for a view without an engine (stage "next slide" picture)
    void setStillMedia(const Json &m);

    // The current picture, at most maxSize (for the phone remote and screenshots)
    QImage grabFrame(QSize maxSize = QSize(1920, 1080));
    // Size of the output being shown (from the resolution setting)
    QSize outputSize() const;

    QSize sizeHint() const override { return QSize(480, 270); }
    bool hasHeightForWidth() const override { return true; }
    int heightForWidth(int w) const override;

protected:
    void paintEvent(QPaintEvent *) override;
    void resizeEvent(QResizeEvent *) override;

private:
    struct Layer {
        Json payload;       // null = empty
        QImage img;         // cached text layer (when no backdrop effects)
        QSize size;
        bool backdrop = false;
    };
    QSize renderSize() const;
    QImage compose(QSize size);
    void prepare(Layer &l, QSize size);
    double progress() const;
    void tick();

    MediaEngine *engine_ = nullptr;
    Json settings_ = Json::object();
    Json stillMedia_;
    Layer cur_, prev_;
    bool instant_ = false;
    bool black_ = false;
    double blackFrom_ = 0, blackTo_ = 0;
    QElapsedTimer clock_;
    int transitionMs_ = 0;
    QTimer anim_;
};
