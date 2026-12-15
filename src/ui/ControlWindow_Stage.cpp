// Right-hand tabs: stage screens and their layouts, timers, stage messages and macros.
#include "ControlWindow.h"

#include "Style.h"
#include "core/I18n.h"
#include "core/StageTimer.h"
#include "core/Store.h"
#include "output/ScreenManager.h"
#include "output/StageView.h"
#include "remote/QlcClient.h"
#include "remote/CompanionClient.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDialogButtonBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QMouseEvent>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSpinBox>
#include <QStyle>
#include <QTimeEdit>
#include <QVBoxLayout>

using I18n::t;

namespace {

void setOnS(QWidget *w, bool on) {
    if (!w || w->property("on").toBool() == on) return;
    w->setProperty("on", on);
    w->style()->unpolish(w);
    w->style()->polish(w);
}

void clearLayout(QLayout *l) {
    while (QLayoutItem *i = l->takeAt(0)) {
        if (i->widget()) { i->widget()->hide(); i->widget()->deleteLater(); }
        if (i->layout()) clearLayout(i->layout());
        delete i;
    }
}

QScrollArea *scrollFor(QWidget *inner, QWidget *parent) {
    auto *s = new QScrollArea(parent);
    s->setWidgetResizable(true);
    s->setFrameShape(QFrame::NoFrame);
    s->setWidget(inner);
    return s;
}

QLabel *hintLabel(const QString &text, QWidget *parent) {
    auto *l = new QLabel(text, parent);
    l->setProperty("hint", true);
    l->setWordWrap(true);
    return l;
}

// A clickable macro row
class MacroRow : public QFrame {
public:
    std::function<void()> onClick;
    using QFrame::QFrame;

protected:
    void mouseReleaseEvent(QMouseEvent *e) override {
        if (e->button() == Qt::LeftButton && rect().contains(e->pos()) && onClick) onClick();
    }
};

const std::vector<std::pair<QString, QString>> &macroActions() {
    static const std::vector<std::pair<QString, QString>> a = {
        {"stageLayout", "Stage display layout"}, {"timerStart", "Start timer"}, {"timerStop", "Stop timer"}, {"timerReset", "Reset timer"},
        {"timerRestart", "Reset and start timer"}, {"stageTimer", "Show timer on stage"}, {"message", "Show stage message"},
        {"messageHide", "Hide stage message"}, {"clearAll", "Clear all"}, {"clearSlide", "Clear slide text"}, {"clearMedia", "Clear media"},
        {"black", "Black screen on/off"}, {"logo", "Logo on/off"}, {"audienceOn", "Audience screens on"}, {"audienceOff", "Audience screens off"},
        {"stageOn", "Stage screens on"}, {"stageOff", "Stage screens off"},
        {"qlcFunction", "Lights (QLC+): function"}, {"qlcWidget", "Lights (QLC+): virtual console"}, {"qlcChannel", "Lights (QLC+): DMX channel"},
        {"companionPress", "Companion: button"}, {"companionVariable", "Companion: set custom variable"}};
    return a;
}
QString actionName(const QString &k) {
    for (const auto &[a, l] : macroActions()) if (a == k) return t(l);
    return k;
}

}  // namespace

// =====================================================================================
// screens config
// =====================================================================================
Json ControlWindow::screensCfg() {
    Json &s = S()["screens"];
    if (!s.is_object() || !pj::at(s, "audience").is_array() || !pj::at(s, "stage").is_array()) s = screens_->screensCfg();
    return s;
}

void ControlWindow::applyScreens() {
    screensCfg();
    const Json &aud = S()["screens"]["audience"];
    S()["resolution"] = aud.empty() ? Json("auto") : Json(ss(pj::str(aud[0], "resolution", "auto")));
    saveSoon();
    screens_->setSettings(S());
    screens_->apply();
    pushSettings();
    renderStageScreens();
}

std::vector<std::pair<QString, QString>> ControlWindow::allLayouts() {
    std::vector<std::pair<QString, QString>> out;
    for (const auto &[k, l] : StageView::builtinLayouts()) out.push_back({k, t(l)});
    for (const auto &l : pj::at(S(), "stageLayouts")) out.push_back({"custom:" + pj::str(l, "id"), QString::fromUtf8("★ ") + pj::str(l, "name")});
    return out;
}

void ControlWindow::setStageLayout(const QString &id, const QString &layout) {
    screensCfg();
    for (auto &sc : S()["screens"]["stage"])
        if (id == "all" || pj::str(sc, "id") == id) sc["layout"] = ss(layout);
    applyScreens();
}

void ControlWindow::setGroup(const QString &kind, bool on) { screens_->setGroup(kind, on); }

// =====================================================================================
// stage tab
// =====================================================================================
QWidget *ControlWindow::buildStageTab() {
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(4, 6, 4, 4);
    auto *h = new QHBoxLayout;
    auto *l = new QLabel(t("Stage screens").toUpper(), w);
    l->setProperty("sublabel", true);
    l->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);   // the label gives way, not the buttons
    l->setMinimumWidth(20);
    auto *lay = Style::button(t(QString::fromUtf8("Layouts…")), t("Design your own stage display layouts"), w);
    auto *scr = Style::button(t(QString::fromUtf8("Screens…")), QString(), w);
    h->addWidget(l);
    h->addStretch(1);
    h->addWidget(lay);
    h->addWidget(scr);
    v->addLayout(h);
    connect(lay, &QPushButton::clicked, this, &ControlWindow::openStageLayouts);
    connect(scr, &QPushButton::clicked, this, &ControlWindow::openScreens);
    stageScreensBox_ = new QWidget(w);
    stageScreensLayout_ = new QVBoxLayout(stageScreensBox_);
    stageScreensLayout_->setContentsMargins(0, 0, 0, 0);
    v->addWidget(scrollFor(stageScreensBox_, w), 1);
    v->addWidget(hintLabel(t("Change a screen's layout here, or set up macros that switch layouts in one click."), w));
    return w;
}

void ControlWindow::renderStageScreens() {
    if (!stageScreensLayout_) return;
    clearLayout(stageScreensLayout_);
    const Json cfg = screensCfg();
    const auto layouts = allLayouts();
    for (const auto &sc : pj::at(cfg, "stage")) {
        auto *row = new QHBoxLayout;
        auto *dot = new QLabel(QString::fromUtf8("●"), stageScreensBox_);
        dot->setStyleSheet(stageOpen_ ? "color:#3ccf6e" : "color:#555a62");
        auto *name = new QLabel(pj::str(sc, "name"), stageScreensBox_);
        auto *combo = new QComboBox(stageScreensBox_);
        for (const auto &[k, lbl] : layouts) combo->addItem(lbl, k);
        combo->setCurrentIndex(std::max(0, combo->findData(pj::str(sc, "layout", "standard"))));
        const QString id = pj::str(sc, "id");
        connect(combo, &QComboBox::activated, this, [this, combo, id] {
            const QString v = combo->currentData().toString();
            QTimer::singleShot(0, this, [this, id, v] { setStageLayout(id, v); });
        });
        row->addWidget(dot);
        row->addWidget(name, 1);
        row->addWidget(combo, 1);
        stageScreensLayout_->addLayout(row);
    }
    if (pj::at(cfg, "stage").empty()) stageScreensLayout_->addWidget(hintLabel(t(QString::fromUtf8("No stage screens. Add one in Screens…")), stageScreensBox_));
    stageScreensLayout_->addStretch(1);
}

// =====================================================================================
// timers
// =====================================================================================
void ControlWindow::sendStage() {
    const Json *tm = pj::findById(pj::at(st(), "timers"), ss(pj::str(st(), "stageTimerId")));
    Json s = {{"timer", tm ? *tm : Json()}, {"timerName", tm ? pj::at(*tm, "name") : Json("")}, {"message", stageMsg_}};
    screens_->setStage(s);
    setOnS(btnMsgShow_, pj::boolean(stageMsg_, "on"));
}

void ControlWindow::timerReset(Json &tm) {
    tm["running"] = false;
    tm["startedAt"] = 0;
    tm["base"] = pj::str(tm, "mode") == "countup" ? 0.0 : pj::num(tm, "duration");
    saveSoon();
    sendStage();
    renderTimers();
}

void ControlWindow::timerStart(Json &tm) {
    if (pj::str(tm, "mode") == "totime" || pj::boolean(tm, "running")) return;
    tm["running"] = true;
    tm["startedAt"] = nowMs();
    saveSoon();
    sendStage();
    renderTimers();
}

void ControlWindow::timerStop(Json &tm) {
    if (!pj::boolean(tm, "running")) return;
    tm["base"] = StageTimer::value(tm);
    tm["running"] = false;
    saveSoon();
    sendStage();
    renderTimers();
}

QWidget *ControlWindow::buildTimersTab() {
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(4, 6, 4, 4);
    auto *h = new QHBoxLayout;
    auto *l = new QLabel(t("Timers").toUpper(), w);
    l->setProperty("sublabel", true);
    auto *add = Style::iconButton(QString::fromUtf8("＋"), t("New timer"), w);
    h->addWidget(l);
    h->addStretch(1);
    h->addWidget(add);
    v->addLayout(h);
    connect(add, &QPushButton::clicked, this, [this] {
        Json &T = pj::arr(st(), "timers");
        const std::string id = uid();
        T.push_back({{"id", id}, {"name", ss(t("Countdown") + " " + QString::number(T.size() + 1))}, {"mode", "countdown"}, {"duration", 600},
                     {"base", 600}, {"running", false}, {"startedAt", 0}, {"target", "12:00"}, {"overrun", true}});
        openTimers_.insert(qs(id));
        saveSoon();
        renderTimers();
    });
    timerBox_ = new QWidget(w);
    timerLayout_ = new QVBoxLayout(timerBox_);
    timerLayout_->setContentsMargins(0, 0, 0, 0);
    timerLayout_->setSpacing(4);
    v->addWidget(scrollFor(timerBox_, w), 1);
    v->addWidget(hintLabel(t(QString::fromUtf8("📺 picks the timer the stage display shows.")), w));
    if (!timerTick_.isActive()) {
        timerTick_.setInterval(250);
        connect(&timerTick_, &QTimer::timeout, this, &ControlWindow::paintTimers);
        timerTick_.start();
    }
    return w;
}

void ControlWindow::renderTimers() {
    if (!timerLayout_) return;
    clearLayout(timerLayout_);
    timerValues_.clear();
    const QString stageId = pj::str(st(), "stageTimerId");
    for (const auto &tmc : pj::at(st(), "timers")) {
        const QString id = pj::str(tmc, "id"), mode = pj::str(tmc, "mode");
        auto timer = [this, id]() -> Json * { return pj::findById(pj::arr(st(), "timers"), ss(id)); };
        const bool open = openTimers_.contains(id), running = pj::boolean(tmc, "running");
        auto *card = new QFrame(timerBox_);
        card->setObjectName("timerRow");
        card->setStyleSheet(QString("#timerRow { background:#1b1f25; border:1px solid %1; border-radius:6px; }").arg(running ? "#3ccf6e" : "#2a2f37"));
        auto *cv = new QVBoxLayout(card);
        cv->setContentsMargins(6, 4, 6, 4);
        auto *top = new QHBoxLayout;
        auto *chev = Style::iconButton(open ? QString::fromUtf8("▾") : QString::fromUtf8("▸"), QString(), card);
        connect(chev, &QPushButton::clicked, this, [this, id] {
            if (openTimers_.contains(id)) openTimers_.remove(id);
            else openTimers_.insert(id);
            QTimer::singleShot(0, this, &ControlWindow::renderTimers);
        });
        auto *info = new QVBoxLayout;
        info->setSpacing(0);
        auto *nm = new QLabel("<b>" + pj::str(tmc, "name").toHtmlEscaped() + "</b>", card);
        auto *val = new QLabel(card);
        val->setStyleSheet("font-size:15pt; font-weight:700; font-family:Consolas,'DejaVu Sans Mono',monospace;");
        timerValues_.append({id, val});
        QString sub = mode == "totime" ? QString::fromUtf8("⏰ ") + t("Countdown to") + " " + pj::str(tmc, "target")
                    : mode == "countup" ? QString::fromUtf8("⏱ ") + t("Elapsed time")
                                        : QString::fromUtf8("⏲ ") + StageTimer::formatLong((long long)pj::num(tmc, "duration")) + " " + t("countdown");
        auto *sl = new QLabel(sub, card);
        sl->setProperty("hint", true);
        info->addWidget(nm);
        info->addWidget(val);
        info->addWidget(sl);
        auto *tv = Style::iconButton(QString::fromUtf8("📺"), t("Show this timer on the stage display"), card);
        setOnS(tv, stageId == id);
        auto *rs = Style::iconButton(QString::fromUtf8("⏮"), t("Reset"), card);
        auto *go = Style::iconButton(running ? QString::fromUtf8("⏸") : QString::fromUtf8("▶"), t(running ? "Pause" : "Start"), card);
        go->setEnabled(mode != "totime");
        top->addWidget(chev);
        top->addLayout(info, 1);
        top->addWidget(tv);
        top->addWidget(rs);
        top->addWidget(go);
        cv->addLayout(top);
        connect(tv, &QPushButton::clicked, this, [this, id] {
            st()["stageTimerId"] = pj::str(st(), "stageTimerId") == id ? Json() : Json(ss(id));
            saveSoon();
            sendStage();
            QTimer::singleShot(0, this, &ControlWindow::renderTimers);
        });
        connect(rs, &QPushButton::clicked, this, [this, timer] { QTimer::singleShot(0, this, [this, timer] { if (Json *x = timer()) timerReset(*x); }); });
        connect(go, &QPushButton::clicked, this, [this, timer] {
            QTimer::singleShot(0, this, [this, timer] {
                if (Json *x = timer()) { if (pj::boolean(*x, "running")) timerStop(*x); else timerStart(*x); }
            });
        });
        if (open) {
            auto *f = new QFormLayout;
            f->setContentsMargins(22, 4, 0, 2);
            auto *name = new QLineEdit(pj::str(tmc, "name"), card);
            f->addRow(t("Name"), name);
            connect(name, &QLineEdit::editingFinished, this, [this, timer, name] {
                Json *x = timer();
                if (!x) return;
                const QString n = name->text().trimmed().isEmpty() ? t("Timer") : name->text().trimmed();
                if (pj::str(*x, "name") == n) return;
                (*x)["name"] = ss(n);
                saveSoon();
                sendStage();
                QTimer::singleShot(0, this, &ControlWindow::renderTimers);
            });
            auto *type = new QComboBox(card);
            type->addItem(QString::fromUtf8("⏲ ") + t("Countdown timer"), "countdown");
            type->addItem(QString::fromUtf8("⏰ ") + t("Countdown to time"), "totime");
            type->addItem(QString::fromUtf8("⏱ ") + t("Elapsed time"), "countup");
            type->setCurrentIndex(std::max(0, type->findData(mode)));
            f->addRow(t("Type"), type);
            connect(type, &QComboBox::activated, this, [this, timer, type] {
                Json *x = timer();
                if (!x) return;
                (*x)["mode"] = ss(type->currentData().toString());
                QTimer::singleShot(0, this, [this, timer] { if (Json *y = timer()) timerReset(*y); });
            });
            if (mode == "countdown") {
                auto *dur = new QLineEdit(StageTimer::formatLong((long long)pj::num(tmc, "duration")), card);
                dur->setPlaceholderText("hh:mm:ss");
                f->addRow(t("Duration"), dur);
                connect(dur, &QLineEdit::editingFinished, this, [this, timer, dur] {
                    Json *x = timer();
                    if (!x) return;
                    const long long d = std::max(0LL, StageTimer::parseDuration(dur->text()));
                    if (d == (long long)pj::num(*x, "duration")) return;
                    (*x)["duration"] = d;
                    QTimer::singleShot(0, this, [this, timer] { if (Json *y = timer()) timerReset(*y); });
                });
            }
            if (mode == "totime") {
                auto *te = new QTimeEdit(QTime::fromString(pj::str(tmc, "target", "00:00"), "HH:mm"), card);
                te->setDisplayFormat("HH:mm");
                f->addRow(t("Time"), te);
                connect(te, &QTimeEdit::editingFinished, this, [this, timer, te] {
                    Json *x = timer();
                    if (!x) return;
                    (*x)["target"] = ss(te->time().toString("HH:mm"));
                    saveSoon();
                    sendStage();
                    QTimer::singleShot(0, this, &ControlWindow::renderTimers);
                });
            }
            if (mode != "countup") {
                auto *ov = new QCheckBox(t("Allows overrun"), card);
                ov->setChecked(pj::at(tmc, "overrun") != Json(false));
                f->addRow(QString(), ov);
                connect(ov, &QCheckBox::toggled, this, [this, timer](bool on) {
                    if (Json *x = timer()) { (*x)["overrun"] = on; saveSoon(); sendStage(); }
                });
            }
            auto *del = Style::button(t("Delete timer"), QString(), card);
            del->setProperty("danger", true);
            f->addRow(QString(), del);
            connect(del, &QPushButton::clicked, this, [this, id] {
                Json *x = pj::findById(pj::arr(st(), "timers"), ss(id));
                if (!x || !ask(QString::fromUtf8("Delete “%1”?").arg(pj::str(*x, "name")))) return;
                Json &T = pj::arr(st(), "timers");
                for (size_t i = 0; i < T.size(); ++i) if (pj::str(T[i], "id") == id) { T.erase(T.begin() + i); break; }
                if (pj::str(st(), "stageTimerId") == id) st()["stageTimerId"] = nullptr;
                saveSoon();
                sendStage();
                QTimer::singleShot(0, this, &ControlWindow::renderTimers);
            });
            cv->addLayout(f);
        }
        timerLayout_->addWidget(card);
    }
    if (pj::at(st(), "timers").empty()) timerLayout_->addWidget(hintLabel(t(QString::fromUtf8("No timers. Click ＋ to add one.")), timerBox_));
    timerLayout_->addStretch(1);
    paintTimers();
}

void ControlWindow::paintTimers() {
    for (const auto &[id, lab] : timerValues_) {
        const Json *tm = pj::findById(pj::at(st(), "timers"), ss(id));
        if (!tm || !lab) continue;
        const long long v = StageTimer::value(*tm);
        lab->setText(StageTimer::formatLong(v));
        QString col = "#e8eaee";
        if (pj::str(*tm, "mode") != "countup") col = v < 0 ? "#ff5a5a" : v <= 60 ? "#fdc906" : col;
        lab->setStyleSheet(QString("font-size:15pt; font-weight:700; font-family:Consolas,'DejaVu Sans Mono',monospace; color:%1;").arg(col));
    }
}

// =====================================================================================
// messages
// =====================================================================================
QWidget *ControlWindow::buildMessagesTab() {
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(4, 6, 4, 4);
    auto *l = new QLabel(t("Message to stage").toUpper(), w);
    l->setProperty("sublabel", true);
    v->addWidget(l);
    stageMsgEdit_ = new QPlainTextEdit(w);
    stageMsgEdit_->setPlaceholderText(t(QString::fromUtf8("Type a message for the stage only…")));
    stageMsgEdit_->setMaximumHeight(80);
    stageMsgEdit_->setPlainText(pj::str(stageMsg_, "text"));
    stageMsgEdit_->installEventFilter(this);
    v->addWidget(stageMsgEdit_);
    auto *g = new QGridLayout;
    g->setSpacing(4);
    const char *presets[] = {"5 minutes left", "Please wrap up", "Slow down", "Speak up / mic", "Repeat chorus", "Go to ending"};
    int k = 0;
    for (const char *p : presets) {
        auto *b = Style::button(t(p), QString(), w);
        const QString text = t(p);
        connect(b, &QPushButton::clicked, this, [this, text] { stageMsgEdit_->setPlainText(text); });
        g->addWidget(b, k / 2, k % 2);
        ++k;
    }
    v->addLayout(g);
    auto *r = new QHBoxLayout;
    stageFlash_ = new QCheckBox(t("Flash"), w);
    stageFlash_->setChecked(pj::boolean(stageMsg_, "flash"));
    btnMsgShow_ = Style::button(t("Show"), QString(), w, true);
    auto *hide = Style::button(t("Hide"), QString(), w);
    r->addWidget(stageFlash_);
    r->addStretch(1);
    r->addWidget(btnMsgShow_);
    r->addWidget(hide);
    v->addLayout(r);
    v->addStretch(1);
    connect(btnMsgShow_, &QPushButton::clicked, this, [this] { showMessage(stageMsgEdit_->toPlainText().trimmed(), stageFlash_->isChecked()); });
    connect(hide, &QPushButton::clicked, this, &ControlWindow::hideMessage);
    connect(stageFlash_, &QCheckBox::toggled, this, [this](bool on) {
        stageMsg_["flash"] = on;
        sendStage();
    });
    return w;
}

void ControlWindow::showMessage(const QString &text, bool flash) {
    stageMsg_ = {{"text", ss(text)}, {"on", !text.isEmpty()}, {"flash", flash}};
    if (stageMsgEdit_ && stageMsgEdit_->toPlainText().trimmed() != text) stageMsgEdit_->setPlainText(text);
    if (stageFlash_) { QSignalBlocker b(stageFlash_); stageFlash_->setChecked(flash); }
    sendStage();
}

void ControlWindow::hideMessage() {
    stageMsg_["on"] = false;
    sendStage();
}

// =====================================================================================
// macros
// =====================================================================================
QWidget *ControlWindow::buildMacrosTab() {
    auto *w = new QWidget;
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(4, 6, 4, 4);
    auto *h = new QHBoxLayout;
    auto *l = new QLabel(t("Macros").toUpper(), w);
    l->setProperty("sublabel", true);
    auto *add = Style::iconButton(QString::fromUtf8("＋"), t("New macro"), w);
    h->addWidget(l);
    h->addStretch(1);
    h->addWidget(add);
    v->addLayout(h);
    connect(add, &QPushButton::clicked, this, [this] { editMacro(QString()); });
    macroBox_ = new QWidget(w);
    macroLayout_ = new QVBoxLayout(macroBox_);
    macroLayout_->setContentsMargins(0, 0, 0, 0);
    macroLayout_->setSpacing(4);
    v->addWidget(scrollFor(macroBox_, w), 1);
    v->addWidget(hintLabel(t(QString::fromUtf8("Click a macro to run it. Click ✎ to edit.")), w));
    return w;
}

static QString describeAction(ControlWindow *cw, const Json &a) {
    const QString type = pj::str(a, "type");
    auto tn = [&](const QString &id) {
        const Json *x = pj::findById(pj::at(cw->st(), "timers"), ss(id));
        return x ? pj::str(*x, "name") : QString::fromUtf8("—");
    };
    if (type == "stageLayout") {
        QString scr = t("All stage screens");
        const QString sid = pj::str(a, "screen", "all");
        if (sid != "all") {
            scr = t("Stage");
            const Json *s = pj::findById(pj::at(cw->screensCfg(), "stage"), ss(sid));
            if (s) scr = pj::str(*s, "name");
        }
        QString lay = pj::str(a, "layout");
        for (const auto &[k, lbl] : cw->allLayouts()) if (k == lay) lay = lbl;
        return scr + QString::fromUtf8(" → ") + lay;
    }
    if (type.startsWith("timer") || type == "stageTimer") return actionName(type) + ": " + (pj::str(a, "timer") == "none" ? t("none") : tn(pj::str(a, "timer")));
    if (type == "message") return t("Message") + QString::fromUtf8(": “") + pj::str(a, "text") + QString::fromUtf8("”");
    if (type == "qlcFunction") {
        const QString mode = pj::str(a, "mode", "start");
        return "QLC+ " + (mode == "stop" ? t("stop") : mode == "toggle" ? t("start/stop") : t("start")) + QString::fromUtf8(" “") + pj::str(a, "functionName") + QString::fromUtf8("”");
    }
    if (type == "qlcWidget") {
        const QString v = pj::str(a, "value", "press");
        const QString what = v == "press" ? t("press") : v == "PLAY" ? t("play") : v == "STOP" ? t("stop") : v == "NEXT" ? t("next cue") : v == "PREV" ? t("previous cue") : v;
        return "QLC+ " + QString::fromUtf8("“") + pj::str(a, "widgetName") + QString::fromUtf8("” ") + what;
    }
    if (type == "companionPress") {
        const QString op = pj::str(a, "op", "press");
        const QString what = op == "down" ? t("hold down") : op == "up" ? t("let go") : op == "rotate-left" ? t("turn left") : op == "rotate-right" ? t("turn right")
                           : op == "step" ? t("go to step") + " " + QString::number(int(pj::num(a, "step", 1))) : t("press");
        return "Companion " + QString("%1/%2/%3 ").arg(int(pj::num(a, "page", 1))).arg(int(pj::num(a, "row", 0))).arg(int(pj::num(a, "column", 0))) + what;
    }
    if (type == "companionVariable")
        return "Companion $(custom:" + pj::str(a, "name") + QString::fromUtf8(") = “") + pj::str(a, "value") + QString::fromUtf8("”");
    if (type == "qlcChannel") return "QLC+ DMX " + QString::number(int(pj::num(a, "address", 1))) + QString::fromUtf8(" → ") + QString::number(int(pj::num(a, "value", 255)));
    return actionName(type);
}

void ControlWindow::renderMacros() {
    if (!macroLayout_) return;
    clearLayout(macroLayout_);
    for (const auto &m : pj::at(st(), "macros")) {
        const QString id = pj::str(m, "id");
        auto *row = new MacroRow(macroBox_);
        row->setObjectName("macroRow");
        row->setCursor(Qt::PointingHandCursor);
        row->setStyleSheet(QString("#macroRow { background:#1b1f25; border:1px solid #2a2f37; border-left:5px solid %1; border-radius:6px; }"
                                   "#macroRow:hover { border-color:#3a414c; border-left-color:%1; }")
                               .arg(pj::str(m, "color", "#0b3275")));
        auto *h = new QHBoxLayout(row);
        h->setContentsMargins(8, 4, 4, 4);
        QStringList d;
        for (const auto &a : pj::at(m, "actions")) d << describeAction(this, a);
        auto *lab = new QLabel("<b>" + pj::str(m, "name").toHtmlEscaped() + "</b><br><span style='color:#8d939c'>" +
                                   (d.isEmpty() ? t("No actions yet") : d.join(QString::fromUtf8(" · "))).toHtmlEscaped() + "</span>",
                               row);
        lab->setWordWrap(true);
        lab->setAttribute(Qt::WA_TransparentForMouseEvents);
        auto *ed = Style::iconButton(QString::fromUtf8("✎"), t("Edit"), row);
        h->addWidget(lab, 1);
        h->addWidget(ed);
        connect(ed, &QPushButton::clicked, this, [this, id] { QTimer::singleShot(0, this, [this, id] { editMacro(id); }); });
        row->onClick = [this, id, row] {
            const Json *mm = pj::findById(pj::at(st(), "macros"), ss(id));
            if (!mm) return;
            const Json copy = *mm;
            row->setStyleSheet(row->styleSheet() + "#macroRow { background:#23402c; }");
            QTimer::singleShot(0, this, [this, copy] { runMacro(copy); });
        };
        macroLayout_->addWidget(row);
    }
    if (pj::at(st(), "macros").empty()) macroLayout_->addWidget(hintLabel(t(QString::fromUtf8("No macros. Click ＋ to make one.")), macroBox_));
    macroLayout_->addStretch(1);
}

QString ControlWindow::fillCompanionText(const QString &text) {
    if (!text.contains('{')) return text;
    const bool live = cur_.on && !liveKey_.isEmpty() && liveKey_ == cur_.key && liveIdx_ >= 0 && liveIdx_ < int(slides_.size());
    QString group;
    if (live) for (int k = liveIdx_; k >= 0 && group.isEmpty(); --k) group = slides_[k].label;
    QString out = text;
    out.replace("{title}", cur_.on ? cur_.title : QString());
    out.replace("{group}", group);
    out.replace("{slide}", live ? QString::number(liveIdx_ + 1) : QString());
    out.replace("{text}", live ? slides_[liveIdx_].text : QString());
    return out;
}

void ControlWindow::runMacro(const Json &m) {
    bool qlcMissed = false;
    for (const auto &a : pj::at(m, "actions")) {
        const QString type = pj::str(a, "type");
        auto timer = [&]() { return pj::findById(pj::arr(st(), "timers"), ss(pj::str(a, "timer"))); };
        if (type == "stageLayout") {
            screensCfg();
            for (auto &sc : S()["screens"]["stage"])
                if (pj::str(a, "screen", "all") == "all" || pj::str(sc, "id") == pj::str(a, "screen")) sc["layout"] = pj::at(a, "layout");
            applyScreens();
        } else if (type == "timerStart") { if (Json *x = timer()) timerStart(*x); }
        else if (type == "timerStop") { if (Json *x = timer()) timerStop(*x); }
        else if (type == "timerReset") { if (Json *x = timer()) timerReset(*x); }
        else if (type == "timerRestart") { if (Json *x = timer()) { timerReset(*x); timerStart(*x); } }
        else if (type == "stageTimer") {
            st()["stageTimerId"] = pj::str(a, "timer") == "none" ? Json() : pj::at(a, "timer");
            saveSoon();
            sendStage();
            renderTimers();
        } else if (type == "message") showMessage(pj::str(a, "text"), pj::boolean(a, "flash"));
        else if (type == "messageHide") hideMessage();
        else if (type == "clearAll") clearAll();
        else if (type == "clearSlide") { if (!hidden_) toggleHide(); }
        else if (type == "clearMedia") setMedia(Json());
        else if (type == "black") toggleBlack();
        else if (type == "logo") toggleLogo();
        else if (type == "audienceOn") setGroup("audience", true);
        else if (type == "audienceOff") setGroup("audience", false);
        else if (type == "stageOn") setGroup("stage", true);
        else if (type == "stageOff") setGroup("stage", false);
        else if (type == "companionPress")
            companion_->button(int(pj::num(a, "page", 1)), int(pj::num(a, "row", 0)), int(pj::num(a, "column", 0)), pj::str(a, "op", "press"), int(pj::num(a, "step", 1)));
        else if (type == "companionVariable") companion_->setVariable(pj::str(a, "name"), fillCompanionText(pj::str(a, "value")));
        else if (type.startsWith("qlc")) {
            if (!qlc_->connected()) { qlcMissed = true; continue; }
            if (type == "qlcFunction") qlc_->function(int(pj::num(a, "function", -1)), pj::str(a, "mode", "start"));
            else if (type == "qlcChannel") qlc_->channel(int(pj::num(a, "address", 1)), int(pj::num(a, "value", 255)));
            else if (type == "qlcWidget") {
                const int wid = int(pj::num(a, "widget", -1));
                const QString v = pj::str(a, "value", "press");
                if (v == "press") {   // a tap: down, then up (a flash button lights only while held)
                    qlc_->widget(wid, "255");
                    QTimer::singleShot(200, qlc_, [q = qlc_, wid] { q->widget(wid, "0"); });
                } else {
                    qlc_->widget(wid, v);
                }
            }
        }
    }
    if (qlcMissed) Style::toast(this, t("QLC+ isn't connected: open Lighting (QLC+) to set it up"));
    renderStageScreens();
    renderMacros();
    Style::toast(this, t(QString::fromUtf8("Ran “%1”").arg(pj::str(m, "name"))));
}

void ControlWindow::editMacro(const QString &id) {
    const Json *existing = id.isEmpty() ? nullptr : pj::findById(pj::at(st(), "macros"), ss(id));
    Json draft = existing ? *existing
                          : Json{{"id", uid()}, {"name", ss(t("New macro"))}, {"color", "#0b3275"},
                                 {"actions", Json::array({{{"type", "stageLayout"}, {"screen", "all"}, {"layout", "lyrics"}}})}};
    const bool isNew = !existing;

    QDialog dlg(this);
    dlg.setWindowTitle(t("Macro"));
    dlg.resize(780, 420);
    auto *v = new QVBoxLayout(&dlg);
    auto *top = new QHBoxLayout;
    auto *name = new QLineEdit(pj::str(draft, "name"), &dlg);
    auto *color = new QPushButton(&dlg);
    color->setFixedWidth(48);
    auto paintColor = [&] { color->setStyleSheet("background:" + pj::str(draft, "color", "#0b3275") + "; border:1px solid #555;"); };
    paintColor();
    connect(color, &QPushButton::clicked, &dlg, [&] {
        QColor c = QColorDialog::getColor(QColor(pj::str(draft, "color", "#0b3275")), &dlg);
        if (c.isValid()) { draft["color"] = ss(c.name()); paintColor(); }
    });
    top->addWidget(new QLabel(t("Name"), &dlg));
    top->addWidget(name, 1);
    top->addWidget(new QLabel(t("Colour"), &dlg));
    top->addWidget(color);
    v->addLayout(top);
    auto *lab = new QLabel(t("Actions").toUpper(), &dlg);
    lab->setProperty("sublabel", true);
    v->addWidget(lab);
    auto *box = new QWidget(&dlg);
    auto *bl = new QVBoxLayout(box);
    bl->setContentsMargins(0, 0, 0, 0);
    v->addWidget(scrollFor(box, &dlg), 1);

    std::function<void()> draw;
    draw = [&] {
        clearLayout(bl);
        Json &acts = draft["actions"];
        if (!acts.is_array()) acts = Json::array();
        for (size_t i = 0; i < acts.size(); ++i) {
            auto *row = new QHBoxLayout;
            auto *type = new QComboBox(box);
            for (const auto &[k, l2] : macroActions()) type->addItem(t(l2), k);
            const QString ty = pj::str(acts[i], "type");
            type->setCurrentIndex(std::max(0, type->findData(ty)));
            row->addWidget(type, 1);
            connect(type, &QComboBox::activated, box, [&, i, type] {
                Json &a = draft["actions"][i];
                a["type"] = ss(type->currentData().toString());
                const QString nt = pj::str(a, "type");
                if (nt == "stageLayout") {
                    if (!pj::truthy(pj::at(a, "screen"))) a["screen"] = "all";
                    if (!pj::truthy(pj::at(a, "layout"))) a["layout"] = "standard";
                }
                if (nt == "qlcFunction" && !a.contains("mode")) a["mode"] = "start";
                if (nt == "qlcWidget" && (!a.contains("value") || !a["value"].is_string())) a["value"] = "press";
                if (nt == "companionPress") {
                    for (const char *k : {"page", "row", "column"}) if (!a.contains(k)) a[k] = std::string(k) == "page" ? 1 : 0;
                    if (!a.contains("op")) a["op"] = "press";
                }
                if (nt == "companionVariable") {
                    if (!a.contains("name")) a["name"] = "pillar_cue";
                    if (!a.contains("value")) a["value"] = "{title}";
                }
                if (nt == "qlcChannel") {
                    if (!a.contains("address")) a["address"] = 1;
                    if (!a.contains("value") || !a["value"].is_number()) a["value"] = 255;
                }
                if ((nt.startsWith("timer") || nt == "stageTimer") && !pj::truthy(pj::at(a, "timer"))) {
                    const Json &T = pj::at(st(), "timers");
                    a["timer"] = T.empty() ? Json("none") : pj::at(T[0], "id");
                }
                QTimer::singleShot(0, &dlg, draw);
            });
            auto combo = [&](const std::vector<std::pair<QString, QString>> &opts, const char *key) {
                auto *c = new QComboBox(box);
                for (const auto &[k, l2] : opts) c->addItem(l2, k);
                c->setCurrentIndex(std::max(0, c->findData(pj::str(acts[i], key))));
                connect(c, &QComboBox::activated, box, [&draft, i, c, key] { draft["actions"][i][key] = ss(c->currentData().toString()); });
                row->addWidget(c, 1);
                return c;
            };
            std::vector<std::pair<QString, QString>> timers;
            for (const auto &tm : pj::at(st(), "timers")) timers.push_back({pj::str(tm, "id"), pj::str(tm, "name")});
            if (ty == "stageLayout") {
                std::vector<std::pair<QString, QString>> scr = {{"all", t("All stage screens")}};
                for (const auto &s : pj::at(screensCfg(), "stage")) scr.push_back({pj::str(s, "id"), pj::str(s, "name")});
                combo(scr, "screen");
                combo(allLayouts(), "layout");
            } else if (ty == "timerStart" || ty == "timerStop" || ty == "timerReset" || ty == "timerRestart") {
                combo(timers, "timer");
            } else if (ty == "stageTimer") {
                timers.insert(timers.begin(), {"none", t("No timer")});
                combo(timers, "timer");
            } else if (ty == "message") {
                auto *e = new QLineEdit(pj::str(acts[i], "text"), box);
                e->setPlaceholderText(t("Message"));
                connect(e, &QLineEdit::textChanged, box, [&draft, i](const QString &s) { draft["actions"][i]["text"] = ss(s); });
                auto *fl = new QCheckBox(t("Flash"), box);
                fl->setChecked(pj::boolean(acts[i], "flash"));
                connect(fl, &QCheckBox::toggled, box, [&draft, i](bool on) { draft["actions"][i]["flash"] = on; });
                row->addWidget(e, 2);
                row->addWidget(fl);
            } else if (ty == "qlcFunction" || ty == "qlcWidget") {
                // what QLC+ has (asked for when it connected), keeping the saved choice when QLC+ isn't running
                const bool fn = ty == "qlcFunction";
                auto *c = new QComboBox(box);
                c->setMinimumWidth(180);
                const char *idKey = fn ? "function" : "widget", *nameKey = fn ? "functionName" : "widgetName";
                const int cur = int(pj::num(acts[i], idKey, -1));
                c->addItem(fn ? t("Choose a function…") : t("Choose a widget…"), -1);
                static const QStringList usable = {"Button", "Slider", "Cue list", "Audio Triggers"};
                for (const auto &it : fn ? qlc_->functions() : qlc_->widgets()) {
                    if (!fn && !it.type.isEmpty() && !usable.contains(it.type)) continue;
                    c->addItem(it.type.isEmpty() ? it.name : it.name + QString::fromUtf8(" · ") + t(it.type), it.id);
                    c->setItemData(c->count() - 1, it.name, Qt::UserRole + 1);
                    c->setItemData(c->count() - 1, it.type, Qt::UserRole + 2);
                }
                if (cur >= 0 && c->findData(cur) < 0) {
                    c->addItem(pj::str(acts[i], nameKey) + QString(" (#%1)").arg(cur), cur);
                    c->setItemData(c->count() - 1, pj::str(acts[i], nameKey), Qt::UserRole + 1);
                    c->setItemData(c->count() - 1, pj::str(acts[i], "widgetType"), Qt::UserRole + 2);
                }
                c->setCurrentIndex(std::max(0, c->findData(cur)));
                connect(c, &QComboBox::activated, box, [&, i, c, idKey, nameKey, fn] {
                    Json &a = draft["actions"][i];
                    a[idKey] = c->currentData().toInt();
                    a[nameKey] = ss(c->currentData(Qt::UserRole + 1).toString());
                    if (!fn) {
                        const QString wt = c->currentData(Qt::UserRole + 2).toString();
                        a["widgetType"] = ss(wt);
                        a["value"] = wt == "Slider" ? "255" : wt == "Cue list" ? "NEXT" : "press";
                        QTimer::singleShot(0, &dlg, draw);
                    }
                });
                row->addWidget(c, 2);
                if (fn) {
                    combo({{"start", t("Start")}, {"stop", t("Stop")}, {"toggle", t("Start or stop (toggle)")}}, "mode");
                } else {
                    const QString wt = pj::str(acts[i], "widgetType");
                    if (wt == "Slider") {
                        auto *sp = new QSpinBox(box);
                        sp->setRange(0, 255);
                        sp->setValue(pj::str(acts[i], "value", "255").toInt());
                        connect(sp, qOverload<int>(&QSpinBox::valueChanged), box, [&draft, i](int val) { draft["actions"][i]["value"] = ss(QString::number(val)); });
                        row->addWidget(sp);
                    } else if (wt == "Cue list") {
                        combo({{"NEXT", t("Next cue")}, {"PREV", t("Previous cue")}, {"PLAY", t("Play")}, {"STOP", t("Stop")}}, "value");
                    } else {
                        combo({{"press", t("Press")}, {"255", t("Hold down")}, {"0", t("Let go")}}, "value");
                    }
                }
                if (!qlc_->connected()) c->setToolTip(t("QLC+ isn't connected, so its list is empty: open Lighting (QLC+) to set it up"));
            } else if (ty == "companionPress") {
                // page/row/column as Companion shows them: 1/0/0 is page 1's top-left button
                auto spin = [&](const char *key, int lo, int hi, int def, const QString &prefix) {
                    auto *sp = new QSpinBox(box);
                    sp->setRange(lo, hi);
                    sp->setPrefix(prefix + " ");
                    sp->setValue(int(pj::num(acts[i], key, def)));
                    sp->setMaximumWidth(std::string(key) == "page" ? 84 : 76);
                    connect(sp, qOverload<int>(&QSpinBox::valueChanged), box, [&draft, i, key](int val) { draft["actions"][i][key] = val; });
                    row->addWidget(sp);
                    return sp;
                };
                spin("page", 1, 99, 1, t("Page"))->setToolTip(t("Companion shows a button's place as page/row/column, for example 1/0/0 for page 1's top-left button"));
                spin("row", 0, 99, 0, t("Row"));
                spin("column", 0, 99, 0, t("Col."))->setToolTip(t("Column"));
                QComboBox *opc = combo({{"press", t("Press")}, {"down", t("Hold down")}, {"up", t("Let go")}, {"rotate-left", t("Turn left")},
                                        {"rotate-right", t("Turn right")}, {"step", t("Go to step")}}, "op");
                connect(opc, &QComboBox::activated, box, [&dlg, &draw] { QTimer::singleShot(0, &dlg, draw); });
                if (pj::str(acts[i], "op") == "step") spin("step", -99, 99, 1, t("Step"));
            } else if (ty == "companionVariable") {
                auto *n = new QLineEdit(pj::str(acts[i], "name"), box);
                n->setPlaceholderText(t("Variable name"));
                n->setToolTip(t("The name of a custom variable in Companion (Variables ▸ Custom Variables), without custom:"));
                connect(n, &QLineEdit::textChanged, box, [&draft, i](const QString &s) { draft["actions"][i]["name"] = ss(s.trimmed()); });
                auto *val = new QLineEdit(pj::str(acts[i], "value"), box);
                val->setPlaceholderText(t("Value"));
                val->setToolTip(t("Text to set. {title} is what's open, {group} the live slide's group, {slide} its number, {text} its words."));
                connect(val, &QLineEdit::textChanged, box, [&draft, i](const QString &s) { draft["actions"][i]["value"] = ss(s); });
                row->addWidget(n, 1);
                row->addWidget(val, 2);
            } else if (ty == "qlcChannel") {
                auto *addr = new QSpinBox(box);
                addr->setRange(1, 512 * 64);
                addr->setPrefix(t("Channel") + " ");
                addr->setToolTip(t("Universe 1 is 1–512, universe 2 is 513–1024, …"));
                addr->setValue(int(pj::num(acts[i], "address", 1)));
                connect(addr, qOverload<int>(&QSpinBox::valueChanged), box, [&draft, i](int val) { draft["actions"][i]["address"] = val; });
                auto *val = new QSpinBox(box);
                val->setRange(0, 255);
                val->setPrefix(t("Value") + " ");
                val->setValue(int(pj::num(acts[i], "value", 255)));
                connect(val, qOverload<int>(&QSpinBox::valueChanged), box, [&draft, i](int v2) { draft["actions"][i]["value"] = v2; });
                row->addWidget(addr, 1);
                row->addWidget(val, 1);
            }
            auto *x = Style::iconButton(QString::fromUtf8("✕"), t("Remove"), box);
            connect(x, &QPushButton::clicked, box, [&, i] {
                draft["actions"].erase(draft["actions"].begin() + i);
                QTimer::singleShot(0, &dlg, draw);
            });
            row->addWidget(x);
            bl->addLayout(row);
        }
        if (acts.empty()) bl->addWidget(hintLabel(t(QString::fromUtf8("No actions. Click ＋ Add action.")), box));
        bl->addStretch(1);
    };
    draw();

    auto *bottom = new QHBoxLayout;
    auto *addA = Style::button(QString::fromUtf8("＋ ") + t("Add action"), QString(), &dlg);
    auto *del = Style::button(t("Delete"), QString(), &dlg);
    del->setProperty("danger", true);
    del->setVisible(!isNew);
    auto *test = Style::button(t("Test"), t("Run these actions now"), &dlg);
    auto *cancel = Style::button(t("Cancel"), QString(), &dlg);
    auto *save = Style::button(t("Save"), QString(), &dlg, true);
    bottom->addWidget(addA);
    bottom->addWidget(del);
    bottom->addStretch(1);
    bottom->addWidget(test);
    bottom->addWidget(cancel);
    bottom->addWidget(save);
    v->addLayout(bottom);
    auto collect = [&] {
        draft["name"] = ss(name->text().trimmed().isEmpty() ? t("Macro") : name->text().trimmed());
    };
    connect(addA, &QPushButton::clicked, &dlg, [&] {
        draft["actions"].push_back({{"type", "message"}, {"text", ss(t("Please wrap up"))}, {"flash", true}});
        draw();
    });
    connect(test, &QPushButton::clicked, &dlg, [&] { collect(); runMacro(draft); });
    connect(cancel, &QPushButton::clicked, &dlg, &QDialog::reject);
    connect(save, &QPushButton::clicked, &dlg, [&] {
        collect();
        Json &M = pj::arr(st(), "macros");
        if (isNew) M.push_back(draft);
        else if (Json *x = pj::findById(M, ss(id))) *x = draft;
        saveSoon();
        dlg.accept();
    });
    connect(del, &QPushButton::clicked, &dlg, [&] {
        if (!ask(QString::fromUtf8("Delete the macro “%1”?").arg(pj::str(draft, "name")))) return;
        Json &M = pj::arr(st(), "macros");
        for (size_t i = 0; i < M.size(); ++i) if (pj::str(M[i], "id") == id) { M.erase(M.begin() + i); break; }
        saveSoon();
        dlg.accept();
    });
    dlg.exec();
    renderMacros();
}
