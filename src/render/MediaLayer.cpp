#include "MediaLayer.h"

#include "SlideRenderer.h"

#include <QAudioDevice>
#include <QAudioOutput>
#include <QMediaDevices>
#include <QMediaPlayer>
#include <QUrl>
#include <QVideoFrame>
#include <QVideoSink>

namespace {
QUrl fileUrl(const QString &p) {
    if (p.startsWith("http:") || p.startsWith("https:") || p.startsWith("file:")) return QUrl(p);
    return QUrl::fromLocalFile(p);
}
}  // namespace

MediaEngine::MediaEngine(QObject *parent) : QObject(parent) {
    player_ = new QMediaPlayer(this);
    audio_ = new QAudioOutput(this);
    sink_ = new QVideoSink(this);
    player_->setAudioOutput(audio_);
    player_->setVideoSink(sink_);
    connect(sink_, &QVideoSink::videoFrameChanged, this, &MediaEngine::onFrame);
    connect(player_, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus s) {
        if (s == QMediaPlayer::LoadedMedia) {
            double in = pj::num(props_, "in");
            if (in > 0) player_->setPosition(qint64(in * 1000));
        }
        if (s == QMediaPlayer::EndOfMedia) {
            if (pj::str(props_, "endAction") == "loop" && !(pj::num(props_, "out") > 0)) return;   // QMediaPlayer loops itself
            if (pj::str(props_, "endAction") == "loop") { player_->setPosition(qint64(pj::num(props_, "in") * 1000)); player_->play(); return; }
            endVideo();
        }
    });
    connect(player_, &QMediaPlayer::positionChanged, this, [this](qint64 ms) {
        double out = pj::num(props_, "out");
        if (!(out > 0) || ms / 1000.0 < out) return;
        if (pj::str(props_, "endAction") == "loop") player_->setPosition(qint64(pj::num(props_, "in") * 1000));
        else endVideo();
    });

    bgPlayer_ = new QMediaPlayer(this);
    bgSink_ = new QVideoSink(this);
    bgPlayer_->setVideoSink(bgSink_);
    bgPlayer_->setLoops(QMediaPlayer::Infinite);
    connect(bgSink_, &QVideoSink::videoFrameChanged, this, &MediaEngine::onBgFrame);

    fadeTimer_.setInterval(16);
    connect(&fadeTimer_, &QTimer::timeout, this, &MediaEngine::fadeStep);
}

void MediaEngine::fadeStep() {
    if (fadeClock_.elapsed() >= fadeMs_) {
        fadeTimer_.stop();
        if (fadingOut_) {   // finished fading out: unload
            fadingOut_ = false;
            shown_ = nullptr;
            if (!media_.is_object()) { player_->stop(); player_->setSource(QUrl()); frame_ = QImage(); setVideoFrame(QVideoFrame()); }
        }
        fadingIn_ = false;
    }
    emit changed();
}

MediaEngine::~MediaEngine() {
    player_->stop();
    bgPlayer_->stop();
}

bool MediaEngine::isVideo() const { return media_.is_object() && pj::str(media_, "type") == "video"; }

double MediaEngine::opacity() const {
    if (!shown_.is_object()) return 0;
    if (!fadingIn_ && !fadingOut_) return 1;
    double t = fadeMs_ > 0 ? std::clamp(fadeClock_.elapsed() / double(fadeMs_), 0.0, 1.0) : 1.0;
    return fadingOut_ ? 1 - t : t;
}

void MediaEngine::setMedia(const Json &m, int transitionMs) {
    QString key = m.is_object() ? pj::str(m, "path") + "|" + pj::str(m, "stamp") : QString();
    if (key == key_) {
        if (m.is_object()) { media_ = m; shown_ = m; updateProps(pj::at(m, "props")); }
        return;
    }
    key_ = key;
    fadeMs_ = std::max(0, transitionMs);
    if (!m.is_object()) {
        media_ = nullptr;
        if (shown_.is_object()) {
            fadingOut_ = true;
            fadingIn_ = false;
            fadeClock_.restart();
            fadeTimer_.start();
            if (fadeMs_ == 0) fadeStep();
        }
        emit changed();
        return;
    }
    const bool wasShown = shown_.is_object() && !fadingOut_;
    media_ = m;
    shown_ = m;
    props_ = SlideRenderer::mediaProps(m);
    fadingOut_ = false;
    if (!wasShown) {   // fade in from nothing; a change from one media to another is a cut
        fadingIn_ = fadeMs_ > 0;
        fadeClock_.restart();
        if (fadingIn_) fadeTimer_.start();
    }
    const QString path = pj::str(m, "path");
    setVideoFrame(QVideoFrame());   // the old video's last frame must not show under the new media
    if (pj::str(m, "type") == "video") {
        frame_ = VideoThumbs::instance().get(path, std::max(0.0, pj::num(props_, "in")));   // something to show until playback starts
        player_->setSource(fileUrl(path));
        applyProps();
        player_->play();
    } else {
        player_->stop();
        player_->setSource(QUrl());
        frame_ = SlideRenderer::loadImage(path);
    }
    emit changed();
}

void MediaEngine::updateProps(const Json &props) {
    if (!media_.is_object()) return;
    media_["props"] = props;
    shown_ = media_;
    props_ = SlideRenderer::mediaProps(media_);
    applyProps();
    emit changed();
}

void MediaEngine::applyProps() {
    audio_->setMuted(userMuted_ || pj::boolean(props_, "mute"));
    audio_->setVolume(float(std::clamp(pj::num(props_, "volume", 1), 0.0, 1.0)));
    player_->setPlaybackRate(std::max(0.1, pj::num(props_, "rate", 1)));
    const bool loop = pj::str(props_, "endAction") == "loop" && !(pj::num(props_, "out") > 0);
    player_->setLoops(loop ? QMediaPlayer::Infinite : 1);
}

void MediaEngine::endVideo() {
    player_->pause();
    if (pj::str(props_, "endAction") == "clear" && shown_.is_object()) {
        fadingOut_ = true;
        fadeClock_.restart();
        fadeTimer_.start();
    }
}

void MediaEngine::onFrame(const QVideoFrame &f) {
    if (!f.isValid()) return;   // frames keep coming while the layer fades out
    setVideoFrame(f);
    emit changed();
}

void MediaEngine::onBgFrame(const QVideoFrame &f) {
    if (!f.isValid()) return;
    setBgVideoFrame(f);
    emit changed();
}

void MediaEngine::setVideoFrame(const QVideoFrame &f) {
    vframe_ = f;
    frameStale_ = f.isValid();
    emit videoFrameChanged(f);
}

void MediaEngine::setBgVideoFrame(const QVideoFrame &f) {
    bgVframe_ = f;
    bgStale_ = f.isValid();
    emit bgVideoFrameChanged(f);
}

QImage MediaEngine::frame() const {
    if (frameStale_) {
        frameStale_ = false;
        QImage img = vframe_.toImage();
        if (!img.isNull()) frame_ = img;
    }
    return frame_;
}

QImage MediaEngine::backgroundFrame() const {
    if (bgStale_) {
        bgStale_ = false;
        QImage img = bgVframe_.toImage();
        if (!img.isNull()) bgFrame_ = img;
    }
    return bgFrame_;
}

void MediaEngine::setBackground(const Json &bg) {
    QString type = pj::str(bg, "type", "color"), file = pj::str(bg, "file");
    QString key = type + "|" + file;
    if (key == bgKey_) return;
    bgKey_ = key;
    bgPlayer_->stop();
    bgFrame_ = QImage();
    setBgVideoFrame(QVideoFrame());
    if (type == "image" && !file.isEmpty()) bgFrame_ = SlideRenderer::loadImage(file);
    if (type == "video" && !file.isEmpty()) {
        bgFrame_ = VideoThumbs::instance().get(file);
        bgPlayer_->setSource(fileUrl(file));
        bgPlayer_->play();
    }
    emit changed();
}

void MediaEngine::control(const QString &cmd) {
    if (!isVideo()) return;
    if (cmd == "toggle") {
        if (player_->playbackState() == QMediaPlayer::PlayingState) player_->pause();
        else player_->play();
    }
    if (cmd == "restart") {
        if (fadingOut_ || !shown_.is_object()) { shown_ = media_; fadingOut_ = false; fadingIn_ = false; }
        player_->setPosition(qint64(pj::num(props_, "in") * 1000));
        player_->play();
        emit changed();
    }
}

void MediaEngine::setMuted(bool m) {
    userMuted_ = m;
    applyProps();
}

void MediaEngine::setAudioDevice(const QAudioDevice &d) {
    const QAudioDevice dev = d.isNull() ? QMediaDevices::defaultAudioOutput() : d;
    if (audio_->device() != dev) audio_->setDevice(dev);
}
QAudioDevice MediaEngine::audioDevice() const { return audio_->device(); }
void MediaEngine::setVolume(double v) { audio_->setVolume(float(std::clamp(v, 0.0, 1.0))); }
bool MediaEngine::stillShowing(const QString &path) const {
    if (path.isEmpty() || !shown_.is_object() || fadingOut_ || pj::str(shown_, "path") != path) return false;
    if (pj::str(shown_, "type") != "video") return true;
    // a video that played to its end (and holds its last frame) starts again
    return player_->mediaStatus() != QMediaPlayer::EndOfMedia;
}

bool MediaEngine::playing() const { return player_->playbackState() == QMediaPlayer::PlayingState; }
double MediaEngine::position() const { return player_->position() / 1000.0; }
double MediaEngine::duration() const { return player_->duration() / 1000.0; }

// ---------------- video thumbnails ----------------

VideoThumbs &VideoThumbs::instance() {
    static VideoThumbs v;
    return v;
}

VideoThumbs::VideoThumbs() {
    player_ = new QMediaPlayer(this);
    sink_ = new QVideoSink(this);
    player_->setVideoSink(sink_);
    timeout_.setSingleShot(true);
    timeout_.setInterval(6000);
    connect(&timeout_, &QTimer::timeout, this, &VideoThumbs::giveUp);
    connect(player_, &QMediaPlayer::mediaStatusChanged, this, [this](QMediaPlayer::MediaStatus s) {
        if (current_.isEmpty()) return;
        if (s == QMediaPlayer::LoadedMedia) {
            durations_[current_] = player_->duration() / 1000.0;
            qint64 at = qint64(std::min(at_, std::max(0.0, player_->duration() / 1000.0 - 0.1)) * 1000);
            player_->setPosition(at);
            player_->play();
        }
        if (s == QMediaPlayer::InvalidMedia) giveUp();
    });
    connect(sink_, &QVideoSink::videoFrameChanged, this, [this](const QVideoFrame &f) {
        if (current_.isEmpty() || !f.isValid()) return;
        if (player_->position() + 50 < qint64(at_ * 1000) && player_->duration() > at_ * 1000) return;   // wait for the seek
        QImage img = f.toImage();
        if (img.isNull()) return;
        if (img.width() > 640) img = img.scaledToWidth(640, Qt::SmoothTransformation);
        cache_.insert(current_, img.convertToFormat(QImage::Format_ARGB32_Premultiplied));
        QString done = current_;
        current_.clear();
        timeout_.stop();
        player_->stop();
        emit ready(done);
        QTimer::singleShot(0, this, &VideoThumbs::next);
    });
}

void VideoThumbs::giveUp() {   // couldn't read this one: remember that and move on
    if (current_.isEmpty()) return;
    cache_.insert(current_, QImage());
    QString done = current_;
    current_.clear();
    timeout_.stop();
    player_->stop();
    emit ready(done);
    QTimer::singleShot(0, this, &VideoThumbs::next);
}

QImage VideoThumbs::get(const QString &path, double at) {
    auto it = cache_.find(path);
    if (it != cache_.end()) return *it;
    for (auto &q : queue_) if (q.first == path) return QImage();
    if (current_ == path) return QImage();
    queue_.enqueue({path, at});
    if (current_.isEmpty()) QTimer::singleShot(0, this, &VideoThumbs::next);
    return QImage();
}

void VideoThumbs::next() {
    if (!current_.isEmpty() || queue_.isEmpty()) return;
    auto [path, at] = queue_.dequeue();
    if (cache_.contains(path)) return next();
    current_ = path;
    at_ = at;
    player_->setSource(fileUrl(path));
    timeout_.start();
}
