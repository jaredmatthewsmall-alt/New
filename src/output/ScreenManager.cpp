#include "ScreenManager.h"
#include <QPointer>
#include <QTimer>

#include "StageView.h"
#include "VideoOutputs.h"
#include "render/SlideView.h"

#include <QGuiApplication>
#include <QIcon>
#include <QRegularExpression>
#include <QResizeEvent>
#include <QScreen>
#include <QWidget>
#include <QWindow>

namespace {
QSize physSize(QScreen *s) { return (QSizeF(s->geometry().size()) * s->devicePixelRatio()).toSize(); }
}

ScreenManager::ScreenManager(MediaEngine *engine, QObject *parent) : QObject(parent), engine_(engine) {
    video_ = new VideoOutputs(engine, this);
    auto changed = [this] {
        apply();
        emit displaysChanged();
    };
    connect(qApp, &QGuiApplication::screenAdded, this, changed);
    // when the user switches to another program and back, make sure every projector is still showing
    connect(qApp, &QGuiApplication::applicationStateChanged, this, [this](Qt::ApplicationState) {
        for (auto &w : wins_)
            if (w) QTimer::singleShot(50, w, &OutputWindow::keepShowing);
    });
    connect(qApp, &QGuiApplication::screenRemoved, this, [changed](QScreen *) { QMetaObject::invokeMethod(qApp, changed, Qt::QueuedConnection); });
}

ScreenManager::~ScreenManager() {
    for (auto &w : wins_)
        if (w) { w->closingByApp = true; w->close(); }
    delete stagePrev_;
    delete video_;
    video_ = nullptr;
}

void ScreenManager::pushVideo() {
    // the feeds look like the main projector (its theme, background and logo)
    const Json cfg = screensCfg();
    const Json &aud = pj::at(cfg, "audience");
    video_->setSettings(pj::at(settings_, "videoOutputs"), settingsFor(aud.is_array() && !aud.empty() ? pj::str(aud[0], "id") : QString()));
}

QString ScreenManager::keyFor(QScreen *s) {
    // Screen names are stable on Windows ("\\.\DISPLAY2"); add the position when two screens share a name
    int same = 0;
    for (QScreen *o : QGuiApplication::screens()) if (o->name() == s->name()) ++same;
    if (same > 1) return QString("%1@%2,%3").arg(s->name()).arg(s->geometry().x()).arg(s->geometry().y());
    return s->name();
}

QScreen *ScreenManager::controlScreen() const {
    if (control_ && control_->windowHandle() && control_->windowHandle()->screen()) return control_->windowHandle()->screen();
    if (control_) if (QScreen *s = control_->screen()) return s;
    return QGuiApplication::primaryScreen();
}

Json ScreenManager::screensCfg() const {
    const Json &s = pj::at(settings_, "screens");
    if (s.is_object() && pj::at(s, "audience").is_array() && pj::at(s, "stage").is_array()) return s;
    Json outDisp = pj::at(settings_, "outputDisplay"), stgDisp = pj::at(settings_, "stageDisplay");
    return {{"audience", Json::array({{{"id", "aud1"}, {"name", "Main Projector"}, {"display", outDisp}, {"resolution", ss(pj::str(settings_, "resolution", "auto"))}}})},
            {"stage", Json::array({{{"id", "stg1"}, {"name", "Stage Screen 1"}, {"display", stgDisp}, {"layout", ss(pj::str(settings_, "stageLayout", "standard"))}}})}};
}

QList<DisplayInfo> ScreenManager::displays() const {
    QList<DisplayInfo> out;
    QScreen *prim = QGuiApplication::primaryScreen(), *ctl = controlScreen();
    int i = 0;
    for (QScreen *s : QGuiApplication::screens()) {
        DisplayInfo d;
        d.key = keyFor(s);
        d.index = ++i;
        d.bounds = s->geometry();
        d.size = physSize(s);
        d.primary = s == prim;
        d.control = s == ctl;
        d.label = QString("Display %1 — %2×%3%4").arg(i).arg(d.size.width()).arg(d.size.height()).arg(d.primary ? " (primary)" : "");
        out << d;
    }
    return out;
}

QHash<QString, QScreen *> ScreenManager::resolveTargets() const {
    const Json cfg = screensCfg();
    const auto all = QGuiApplication::screens();
    QScreen *ctl = controlScreen();
    QSet<QScreen *> used;
    QHash<QString, QScreen *> out;
    QSet<QString> windowed;
    for (const char *g : {"audience", "stage"})
        for (const auto &sc : pj::at(cfg, g)) {
            QString id = pj::str(sc, "id");
            QString disp = pj::toQString(pj::at(sc, "display"));
            if (disp == "window") { out.insert(id, nullptr); continue; }
            for (QScreen *s : all)
                if (!disp.isEmpty() && keyFor(s) == disp) { out.insert(id, s); used.insert(s); break; }
        }
    for (const char *g : {"audience", "stage"})
        for (const auto &sc : pj::at(cfg, g)) {
            QString id = pj::str(sc, "id");
            if (out.contains(id)) continue;
            QScreen *free = nullptr;
            for (QScreen *s : all)
                if (s != ctl && !used.contains(s)) { free = s; break; }
            if (free) used.insert(free);
            out.insert(id, free);
        }
    return out;
}

QHash<QString, QString> ScreenManager::targets() const {
    QHash<QString, QString> out;
    auto t = resolveTargets();
    for (auto it = t.begin(); it != t.end(); ++it) out.insert(it.key(), it.value() ? keyFor(it.value()) : QString("window"));
    return out;
}

QSize ScreenManager::mainAudienceSize() const {
    const Json cfg = screensCfg();
    const Json &aud = pj::at(cfg, "audience");
    if (aud.is_array() && !aud.empty()) {
        QScreen *s = resolveTargets().value(pj::str(aud[0], "id"));
        if (s) return physSize(s);
    }
    return QSize(1920, 1080);
}

Json ScreenManager::settingsFor(const QString &id) const {
    const Json cfg = screensCfg();
    Json aud;
    for (const auto &sc : pj::at(cfg, "audience")) if (pj::str(sc, "id") == id) aud = sc;
    if (aud.is_null() && !pj::at(cfg, "audience").empty()) aud = pj::at(cfg, "audience")[0];
    Json s = settings_;
    QString res = pj::str(aud, "resolution");
    if (res.isEmpty()) res = pj::str(settings_, "resolution", "auto");
    s["resolution"] = ss(res);
    QScreen *t = aud.is_object() ? resolveTargets().value(pj::str(aud, "id")) : nullptr;
    QSize sz = t ? physSize(t) : QSize(1920, 1080);
    s["autoSize"] = {{"w", sz.width()}, {"h", sz.height()}};
    return s;
}

Json ScreenManager::stageFor(const QString &id) const {
    const Json cfg = screensCfg();
    Json sc;
    for (const auto &x : pj::at(cfg, "stage")) if (pj::str(x, "id") == id) sc = x;
    if (sc.is_null() && id.isEmpty() && !pj::at(cfg, "stage").empty()) sc = pj::at(cfg, "stage")[0];
    QString layout = pj::str(sc, "layout", "standard");
    Json custom;
    if (layout.startsWith("custom:")) {
        for (const auto &l : pj::at(settings_, "stageLayouts"))
            if ("custom:" + pj::str(l, "id") == layout) custom = l;
        if (custom.is_null()) layout = "standard";
    }
    Json st = stage_;
    st["layout"] = ss(layout);
    st["custom"] = custom;
    st["screenName"] = ss(pj::str(sc, "name"));
    return st;
}

void ScreenManager::setSettings(const Json &s) {
    settings_ = s;
    for (auto &w : wins_) if (w) pushTo(w);
    pushVideo();
    if (stagePrev_) {
        stagePrev_->setSettings(settingsFor(QString()));
        stagePrev_->setStage(stageFor(QString()));
    }
    apply();
}

void ScreenManager::setLive(const Json &payload) {
    live_ = payload;
    video_->setLive(payload);
    for (auto &w : wins_) {
        if (!w) continue;
        if (w->slideView()) w->slideView()->showPayload(payload);
        if (w->stageView()) w->stageView()->setLive(payload);
    }
    if (stagePrev_) stagePrev_->setLive(payload);
}

void ScreenManager::setStage(const Json &stage) {
    stage_ = stage.is_object() ? stage : Json::object();
    for (auto &w : wins_) if (w && w->stageView()) w->stageView()->setStage(stageFor(w->id()));
    if (stagePrev_) stagePrev_->setStage(stageFor(QString()));
}

void ScreenManager::setGroup(const QString &kind, bool on) {
    if (kind == "stage") stageOn_ = on;
    else audienceOn_ = on;
    apply();
}

void ScreenManager::pushTo(OutputWindow *w) {
    if (w->slideView()) {
        w->slideView()->setSettings(settingsFor(w->id()));
        QResizeEvent ev(w->size(), w->size());
        QCoreApplication::sendEvent(w, &ev);
    }
    if (w->stageView()) {
        w->stageView()->setSettings(settingsFor(QString()));
        w->stageView()->setStage(stageFor(w->id()));
    }
}

void ScreenManager::apply() {
    const Json cfg = screensCfg();
    const auto targets = resolveTargets();
    struct Want { Json sc; OutputWindow::Kind kind; };
    QList<QPair<QString, Want>> want;
    if (audienceOn_) for (const auto &sc : pj::at(cfg, "audience")) want.append({pj::str(sc, "id"), {sc, OutputWindow::Audience}});
    if (stageOn_) for (const auto &sc : pj::at(cfg, "stage")) want.append({pj::str(sc, "id"), {sc, OutputWindow::Stage}});
    auto wanted = [&](const QString &id) { for (auto &p : want) if (p.first == id) return true; return false; };
    for (auto it = wins_.begin(); it != wins_.end();) {
        OutputWindow *w = it.value();
        QScreen *t = targets.value(it.key());
        QString key = t ? keyFor(t) : QString("window");
        if (!w || !wanted(it.key()) || w->target != key) {
            if (w) { w->closingByApp = true; w->close(); }
            it = wins_.erase(it);
        } else ++it;
    }
    int n = 0;
    for (auto &[id, wnt] : want) {
        if (OutputWindow *w = wins_.value(id)) {
            w->setWindowTitle(pj::str(wnt.sc, "name") + " — Pillar");
            if (w->kind() == wnt.kind) { pushTo(w); continue; }
            w->closingByApp = true;
            w->close();
        }
        createWindow(wnt.sc, wnt.kind, targets.value(id), n++);
    }
    if (audienceOn_ && !firstAudience()) audienceOn_ = false;
    emit groupChanged("audience", audienceOn_);
    emit groupChanged("stage", stageOn_);
}

void ScreenManager::createWindow(const Json &sc, OutputWindow::Kind kind, QScreen *target, int n) {
    const QString id = pj::str(sc, "id");
    auto *w = new OutputWindow(kind, id, engine_);
    w->target = target ? keyFor(target) : QString("window");
    w->setWindowTitle(pj::str(sc, "name") + " — Pillar");
    w->setWindowIcon(QIcon(":/pillar/icon.png"));
    wins_.insert(id, w);
    pushTo(w);
    if (w->slideView()) w->slideView()->showPayload(live_);
    if (w->stageView()) w->stageView()->setLive(live_.is_object() ? live_ : Json::object());
    connect(w, &OutputWindow::nav, this, &ScreenManager::nav);
    connect(w, &OutputWindow::closedByUser, this, [this, id, kind] {
        wins_.remove(id);
        bool any = false;
        for (auto &o : wins_) if (o && o->kind() == kind) any = true;
        // Closing the last window of a group turns that group off
        if (!any) {
            if (kind == OutputWindow::Stage) stageOn_ = false;
            else audienceOn_ = false;
            emit groupChanged(kind == OutputWindow::Stage ? "stage" : "audience", false);
        }
    });
    if (!target) {
        QSize out(960, 540);
        QString res = pj::str(sc, "resolution");
        QRegularExpressionMatch m = QRegularExpression("^(\\d+)x(\\d+)$").match(res);
        if (kind == OutputWindow::Audience && m.hasMatch()) out.setHeight(qRound(960.0 * m.captured(2).toInt() / m.captured(1).toInt()));
        w->resize(out);
        QScreen *ctl = controlScreen();
        QRect g = ctl->availableGeometry();
        w->move(g.center() - QPoint(out.width() / 2, out.height() / 2) + QPoint(40 * n, 40 * n));
        w->setCursor(Qt::ArrowCursor);
        w->show();
    } else {
        // Stays on top and never takes the focus, so switching between programs on the main monitor
        // doesn't minimize it or show the desktop on the projector
        w->setWindowFlags(Qt::Window | Qt::FramelessWindowHint | Qt::WindowStaysOnTopHint | Qt::WindowDoesNotAcceptFocus | Qt::Tool);
        w->setAttribute(Qt::WA_ShowWithoutActivating);
        w->onDisplay = true;
        // Put the window on its screen before it is shown: with displays at different scaling (a 4K TV
        // at 150% next to a monitor at 100%) a window placed by geometry alone can open on the wrong
        // display, or nowhere to be seen
        w->winId();   // makes the native window, so it can be given a screen
        if (w->windowHandle()) w->windowHandle()->setScreen(target);
        w->setGeometry(target->geometry());
        w->showFullScreen();
        // and check it got there (Windows sometimes moves it back while the display changes mode)
        QPointer<OutputWindow> pw(w);
        QPointer<QScreen> pt(target);
        for (int ms : {400, 1500})
            QTimer::singleShot(ms, this, [pw, pt] {
                if (!pw || !pt || !pw->windowHandle()) return;
                if (pw->windowHandle()->screen() == pt && pw->geometry() == pt->geometry()) return;
                pw->showNormal();
                pw->windowHandle()->setScreen(pt);
                pw->setGeometry(pt->geometry());
                pw->showFullScreen();
            });
    }
    if (control_) control_->activateWindow();
}

OutputWindow *ScreenManager::firstAudience() const {
    const Json cfg = screensCfg();
    for (const auto &sc : pj::at(cfg, "audience")) {
        OutputWindow *w = wins_.value(pj::str(sc, "id"));
        if (w) return w;
    }
    return nullptr;
}

void ScreenManager::identify() {
    const Json cfg = screensCfg();
    const auto t = targets();
    QScreen *ctl = controlScreen(), *prim = QGuiApplication::primaryScreen();
    int i = 0;
    for (QScreen *s : QGuiApplication::screens()) {
        ++i;
        QStringList names;
        for (const char *g : {"audience", "stage"})
            for (const auto &sc : pj::at(cfg, g))
                if (t.value(pj::str(sc, "id")) == keyFor(s)) names << pj::str(sc, "name");
        if (s == ctl) names << "Pillar controls";
        QSize sz = physSize(s);
        auto *o = new IdentifyOverlay(i, QString("%1 × %2%3").arg(sz.width()).arg(sz.height()).arg(s == prim ? " · primary" : ""),
                                      names.isEmpty() ? QString("Not used") : names.join(" · "));
        o->setGeometry(s->geometry());
        o->show();
        if (o->windowHandle()) o->windowHandle()->setScreen(s);
        o->setGeometry(s->geometry());
    }
}

QImage ScreenManager::stagePreview(QSize size) {
    if (!stagePrev_) {
        stagePrev_ = new StageView(engine_);
        stagePrev_->setAttribute(Qt::WA_DontShowOnScreen);
        stagePrev_->setSettings(settingsFor(QString()));
        stagePrev_->setStage(stageFor(QString()));
        stagePrev_->setLive(live_.is_object() ? live_ : Json::object());
        stagePrev_->show();
    }
    if (stagePrev_->size() != size) stagePrev_->resize(size);
    QImage img(size, QImage::Format_RGB32);
    img.fill(Qt::black);
    stagePrev_->render(&img);
    return img;
}
