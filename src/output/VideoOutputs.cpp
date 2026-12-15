#include "VideoOutputs.h"

#include "render/SlideView.h"

#include <QRegularExpression>
#include <QSet>

VideoOutputs::VideoOutputs(MediaEngine *engine, QObject *parent) : QObject(parent), engine_(engine) {
    // receivers come and go: refresh the status lines now and then
    statusTimer_.setInterval(2000);
    connect(&statusTimer_, &QTimer::timeout, this, [this] { if (!feeds_.empty()) emit statusChanged(); });
    statusTimer_.start();
}

VideoOutputs::~VideoOutputs() {
    for (auto &[id, f] : feeds_) {
        f->timer.stop();
        f->sink.reset();
        delete f->view;
    }
}

Json VideoOutputs::defaults(const QString &kind) {
    if (kind == "spout") return {{"kind", "spout"}, {"enabled", true}, {"resolution", "1920x1080"}, {"fps", "30"}, {"alpha", false}};
    if (kind == "syphon") return {{"kind", "syphon"}, {"enabled", true}, {"resolution", "1920x1080"}, {"fps", "30"}, {"alpha", false}};
    if (kind == "decklink") return {{"kind", "decklink"}, {"enabled", true}, {"device", ""}, {"mode", "1080p29.97"}, {"key", "off"}};
    return {{"kind", "ndi"}, {"enabled", true}, {"resolution", "1920x1080"}, {"fps", "29.97"}, {"alpha", false}};
}

Json VideoOutputs::feedSettings(const Feed &f) const {
    Json s = slideSettings_;
    s["resolution"] = ss(QString("%1x%2").arg(f.size.width()).arg(f.size.height()));
    s["autoSize"] = {{"w", f.size.width()}, {"h", f.size.height()}};
    return s;
}

void VideoOutputs::setSettings(const Json &outputs, const Json &slideSettings) {
    slideSettings_ = slideSettings.is_object() ? slideSettings : Json::object();
    QSet<QString> keep;
    if (outputs.is_array())
        for (const auto &o : outputs) {
            const QString id = pj::str(o, "id");
            if (id.isEmpty() || !pj::boolean(o, "enabled", true)) continue;
            keep.insert(id);
            auto it = feeds_.find(id);
            // the slide settings never need a restart; the output's own settings do
            Json cfg = o;
            cfg.erase("name");
            if (it != feeds_.end() && it->second->cfg == cfg) {
                // (an output that couldn't start has no view; it's retried when its settings change)
                if (it->second->view) it->second->view->setSettings(feedSettings(*it->second));
                continue;
            }
            if (it != feeds_.end()) {
                it->second->timer.stop();
                it->second->sink.reset();
                delete it->second->view;
                feeds_.erase(it);
            }
            auto f = std::make_unique<Feed>();
            f->cfg = cfg;
            start(*f);
            feeds_[id] = std::move(f);
        }
    for (auto it = feeds_.begin(); it != feeds_.end();) {
        if (keep.contains(it->first)) { ++it; continue; }
        it->second->timer.stop();
        it->second->sink.reset();
        delete it->second->view;
        it = feeds_.erase(it);
    }
    emit statusChanged();
}

void VideoOutputs::start(Feed &f) {
    const QString kind = pj::str(f.cfg, "kind", "ndi");
    if (kind == "decklink") {
        const QString key = pj::str(f.cfg, "key", "off");
        auto *dl = new DeckLinkSink(pj::str(f.cfg, "device"), pj::str(f.cfg, "mode"), key);
        f.sink.reset(dl);
        if (!dl->ok()) { f.error = dl->error(); f.sink.reset(); return; }
        f.transparent = key != "off";
        f.pushEveryTick = false;   // the card repeats the newest picture by itself
    } else {
        QSize size(1920, 1080);
        const QRegularExpressionMatch m = QRegularExpression("^(\\d+)x(\\d+)$").match(pj::str(f.cfg, "resolution", "1920x1080"));
        if (m.hasMatch()) size = QSize(std::clamp(m.captured(1).toInt(), 160, 7680), std::clamp(m.captured(2).toInt(), 90, 4320));
        f.transparent = pj::boolean(f.cfg, "alpha");
        if (kind == "spout") {
            QString name = pj::str(f.cfg, "spoutName").trimmed();
            if (name.isEmpty()) name = "Pillar";
            auto *sp = new SpoutSink(name, size, pj::str(f.cfg, "fps", "30"), f.transparent);
            f.sink.reset(sp);
            if (!sp->ok()) { f.error = sp->error(); f.sink.reset(); return; }
        }
#ifdef PILLAR_SYPHON
        else if (kind == "syphon") {
            QString name = pj::str(f.cfg, "syphonName").trimmed();
            if (name.isEmpty()) name = "Pillar";
            auto *sy = new SyphonSink(name, size, pj::str(f.cfg, "fps", "30"), f.transparent);
            f.sink.reset(sy);
            if (!sy->ok()) { f.error = sy->error(); f.sink.reset(); return; }
        }
#endif
        else if (kind == "syphon") {
            f.error = "Syphon output is only available on macOS";
            return;
        } else {
            QString name = pj::str(f.cfg, "ndiName").trimmed();
            if (name.isEmpty()) name = "Pillar";
            auto *ndi = new NdiSink(name, size, pj::str(f.cfg, "fps", "29.97"), f.transparent);
            f.sink.reset(ndi);
            if (!ndi->ok()) { f.error = ndi->error(); f.sink.reset(); return; }
        }
    }
    f.size = f.sink->frameSize();
    f.view = new SlideView(engine_, nullptr, false);
    f.view->setAttribute(Qt::WA_DontShowOnScreen);
    f.view->setSettings(feedSettings(f));
    f.view->showPayload(live_);
    f.timer.setTimerType(Qt::PreciseTimer);
    f.timer.setInterval(std::max(1, int(1000.0 * f.sink->rateD() / std::max(1, f.sink->rateN()))));
    Feed *fp = &f;
    connect(&f.timer, &QTimer::timeout, this, [this, fp] { tick(*fp); });
    f.timer.start();
    tick(f);
}

void VideoOutputs::tick(Feed &f) {
    if (!f.sink || !f.view) return;
    const bool fresh = f.view->takeDirty() || f.last.isNull();
    if (fresh) f.last = f.view->renderOutput(f.size, f.transparent);
    if (fresh || f.pushEveryTick) {
        f.sink->push(f.last);
        ++f.frames;
    }
}

void VideoOutputs::setLive(const Json &payload) {
    live_ = payload;
    for (auto &[id, f] : feeds_)
        if (f->view) f->view->showPayload(payload);
}

QString VideoOutputs::status(const QString &id) const {
    auto it = feeds_.find(id);
    if (it == feeds_.end()) return QString("Off");
    if (!it->second->sink) return it->second->error;
    return it->second->sink->status();
}

bool VideoOutputs::running(const QString &id) const {
    auto it = feeds_.find(id);
    return it != feeds_.end() && it->second->sink;
}

QImage VideoOutputs::lastFrame(const QString &id) const {
    auto it = feeds_.find(id);
    return it == feeds_.end() ? QImage() : it->second->last;
}

qint64 VideoOutputs::framesSent(const QString &id) const {
    auto it = feeds_.find(id);
    return it == feeds_.end() ? 0 : it->second->frames;
}
