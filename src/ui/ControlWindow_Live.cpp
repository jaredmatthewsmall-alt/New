// The right-hand column: live preview (audience or stage), media bar, live buttons, clear buttons
// and clear groups. The tabs under them (stage, timers, messages, macros) are in ControlWindow_Stage.cpp.
#include "ControlWindow.h"

#include "Style.h"
#include "core/I18n.h"
#include "core/StageTimer.h"
#include "output/ScreenManager.h"
#include "render/MediaLayer.h"
#include "render/SlideRenderer.h"
#include "render/SlideView.h"

#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QMenu>
#include <QPushButton>
#include <QSlider>
#include <QStyle>
#include <QTabWidget>
#include <QVBoxLayout>

using I18n::t;

namespace {
void setOnL(QWidget *w, bool on) {
    if (!w || w->property("on").toBool() == on) return;
    w->setProperty("on", on);
    w->style()->unpolish(w);
    w->style()->polish(w);
}
}  // namespace

QWidget *ControlWindow::buildRight() {
    auto *w = new QWidget(this);
    w->setObjectName("rightCol");
    w->setMinimumWidth(330);
    auto *v = new QVBoxLayout(w);
    v->setContentsMargins(8, 6, 8, 6);
    v->setSpacing(5);

    auto *head = new QHBoxLayout;
    auto *live = new QLabel("<span style='color:#ff5a5a;font-weight:800'>" + t("LIVE") + "</span>", w);
    live->setProperty("sublabel", true);
    liveLabel_ = new QLabel(w);
    liveLabel_->setProperty("hint", true);
    liveLabel_->setMinimumWidth(10);
    head->addWidget(live);
    head->addWidget(liveLabel_, 1);
    v->addLayout(head);

    preview_ = new SlideView(engine_, w);
    preview_->setMinimumSize(200, 113);
    preview_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    v->addWidget(preview_);
    stagePreview_ = new QLabel(w);
    stagePreview_->setAlignment(Qt::AlignCenter);
    stagePreview_->setMinimumSize(200, 113);
    stagePreview_->setStyleSheet("background:#000; border:1px solid #2a2f37;");
    stagePreview_->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
    stagePreview_->hide();
    v->addWidget(stagePreview_);
    auto *pvRow = new QHBoxLayout;
    // the screens themselves: on or off (as the toolbar's Live button and F5 do for the audience)
    btnAudOn_ = Style::button(QString(), t("Turn the audience screens on or off (F5)"), w);
    btnAudOn_->setObjectName("audienceOnOff");
    btnStgOn_ = Style::button(QString(), t("Turn the stage screens on or off"), w);
    btnStgOn_->setObjectName("stageOnOff");
    connect(btnAudOn_, &QPushButton::clicked, this, [this] { setGroup("audience", !outputOpen_); });
    connect(btnStgOn_, &QPushButton::clicked, this, [this] { setGroup("stage", !stageOpen_); });
    pvRow->addWidget(btnAudOn_);
    pvRow->addWidget(btnStgOn_);
    paintScreenToggles();
    pvRow->addStretch(1);
    btnPvScreen_ = Style::button(t("Audience") + QString::fromUtf8(" ▾"), t("What the preview shows"), w);
    btnPvScreen_->setFlat(true);
    connect(btnPvScreen_, &QPushButton::clicked, this, [this] {
        QMenu m(this);
        QAction *a = m.addAction(t("Audience"), this, [this] { setPreviewScreen("audience"); });
        a->setCheckable(true);
        a->setChecked(pj::str(S(), "previewScreen") != "stage");
        QAction *b = m.addAction(t("Stage"), this, [this] { setPreviewScreen("stage"); });
        b->setCheckable(true);
        b->setChecked(pj::str(S(), "previewScreen") == "stage");
        m.exec(btnPvScreen_->mapToGlobal(QPoint(0, btnPvScreen_->height())));
    });
    pvRow->addWidget(btnPvScreen_);
    v->addLayout(pvRow);

    // media bar
    mediaBar_ = new QWidget(w);
    auto *mb = new QHBoxLayout(mediaBar_);
    mb->setContentsMargins(0, 0, 0, 0);
    mb->setSpacing(3);
    auto *restart = Style::iconButton(QString::fromUtf8("⏮"), t("Restart video"), mediaBar_);
    auto *play = Style::iconButton(QString::fromUtf8("⏯"), t("Pause / play video"), mediaBar_);
    mediaProg_ = new QSlider(Qt::Horizontal, mediaBar_);
    mediaProg_->setRange(0, 1000);
    mediaProg_->setEnabled(false);
    mediaTime_ = new QLabel(mediaBar_);
    mediaTime_->setProperty("hint", true);
    mediaTime_->setMinimumWidth(48);
    btnMediaMute_ = Style::iconButton(QString::fromUtf8("🔊"), t("Mute / unmute"), mediaBar_);
    mediaVol_ = new QSlider(Qt::Horizontal, mediaBar_);
    mediaVol_->setRange(0, 100);
    mediaVol_->setFixedWidth(60);
    mediaVol_->setToolTip(t("Volume"));
    auto *props = Style::iconButton(QString::fromUtf8("⚙"), t("Media properties"), mediaBar_);
    mb->addWidget(restart);
    mb->addWidget(play);
    mb->addWidget(mediaProg_, 1);
    mb->addWidget(mediaTime_);
    mb->addWidget(btnMediaMute_);
    mb->addWidget(mediaVol_);
    mb->addWidget(props);
    mediaBar_->hide();
    v->addWidget(mediaBar_);
    connect(restart, &QPushButton::clicked, this, [this] { engine_->control("restart"); });
    connect(play, &QPushButton::clicked, this, [this] { engine_->control("toggle"); });
    connect(props, &QPushButton::clicked, this, [this] { openMediaInspector(Json{{"live", true}}); });
    auto quickProp = [this](const char *k, const Json &val) {
        if (!media_.is_object()) return;
        Json P = SlideRenderer::mediaProps(media_);
        P[k] = val;
        media_["props"] = P;
        engine_->updateProps(P);
        if (Json *f = findMediaFile(pj::str(media_, "id"))) {
            (*f)["props"] = P;
            saveSoon();
        }
        paintMediaBar();
    };
    connect(btnMediaMute_, &QPushButton::clicked, this, [this, quickProp] {
        quickProp("mute", !pj::boolean(SlideRenderer::mediaProps(media_), "mute"));
    });
    connect(mediaVol_, &QSlider::valueChanged, this, [quickProp](int x) { quickProp("volume", x / 100.0); });

    // live buttons
    auto *lb = new QHBoxLayout;
    lb->setSpacing(4);
    auto *prev = Style::button(QString::fromUtf8("◀"), t(QString::fromUtf8("Previous (←)")), w);
    auto *next = Style::button(QString::fromUtf8("▶"), t(QString::fromUtf8("Next (→ / Space)")), w);
    btnBlack_ = Style::button(t("Black"), t("Black screen (B)"), w);
    btnLogo_ = Style::button(t("Logo"), t("Show logo (L)"), w);
    for (auto *b : {prev, next, btnBlack_, btnLogo_}) lb->addWidget(b);
    v->addLayout(lb);
    connect(prev, &QPushButton::clicked, this, [this] { nav("prev"); });
    connect(next, &QPushButton::clicked, this, [this] { nav("next"); });
    connect(btnBlack_, &QPushButton::clicked, this, &ControlWindow::toggleBlack);
    connect(btnLogo_, &QPushButton::clicked, this, &ControlWindow::toggleLogo);

    auto *cl = new QLabel(t("Clear").toUpper(), w);
    cl->setProperty("sublabel", true);
    v->addWidget(cl);
    auto *cb = new QHBoxLayout;
    cb->setSpacing(4);
    auto *all = Style::button(t("All"), t("Clear everything (Esc)"), w);
    btnClearText_ = Style::button(t("Slide"), t("Hide slide text (C)"), w);
    btnClearMedia_ = Style::button(t("Media"), t("Remove media (M)"), w);
    for (auto *b : {all, btnClearText_, btnClearMedia_}) cb->addWidget(b);
    v->addLayout(cb);
    connect(all, &QPushButton::clicked, this, &ControlWindow::clearAll);
    connect(btnClearText_, &QPushButton::clicked, this, &ControlWindow::toggleHide);
    connect(btnClearMedia_, &QPushButton::clicked, this, [this] { setMedia(Json()); });
    clearGroupsBox_ = new QWidget(w);
    clearGroupsLayout_ = new QGridLayout(clearGroupsBox_);   // two per row, so long names never crowd the column
    clearGroupsLayout_->setContentsMargins(0, 0, 0, 0);
    clearGroupsLayout_->setSpacing(4);
    v->addWidget(clearGroupsBox_);

    // tabs
    rtabs_ = new QTabWidget(w);
    rtabs_->setDocumentMode(true);
    rtabs_->setUsesScrollButtons(false);
    rtabs_->setElideMode(Qt::ElideNone);
    rtabs_->addTab(buildStageTab(), QString::fromUtf8("▣ ") + t("Stage"));
    rtabs_->addTab(buildTimersTab(), QString::fromUtf8("⏱ ") + t("Timers"));
    rtabs_->addTab(buildMessagesTab(), QString::fromUtf8("✉ ") + t("Messages"));
    rtabs_->addTab(buildMacrosTab(), "[M] " + t("Macros"));
    rtabs_->setCurrentIndex(std::clamp(pj::integer(S(), "rightTab", 0), 0, 3));
    connect(rtabs_, &QTabWidget::currentChanged, this, [this](int i) {
        S()["rightTab"] = i;
        saveSoon();
    });
    v->addWidget(rtabs_, 1);

    // ticking
    if (!mediaTick_.isActive()) {
        mediaTick_.setInterval(250);
        connect(&mediaTick_, &QTimer::timeout, this, &ControlWindow::tickMedia);
        mediaTick_.start();
        stagePrevTick_.setInterval(500);
        connect(&stagePrevTick_, &QTimer::timeout, this, &ControlWindow::updatePreviewScreen);
    }
    return w;
}

void ControlWindow::paintMediaBar() {
    if (!btnMediaMute_) return;
    Json P = SlideRenderer::mediaProps(media_.is_object() ? media_ : Json::object());
    const bool mute = pj::boolean(P, "mute");
    btnMediaMute_->setText(mute ? QString::fromUtf8("🔇") : QString::fromUtf8("🔊"));
    setOnL(btnMediaMute_, mute);
    if (!mediaVol_->isSliderDown()) {
        QSignalBlocker b(mediaVol_);
        mediaVol_->setValue(int(std::round(pj::num(P, "volume", 1) * 100)));
    }
}

void ControlWindow::tickMedia() {
    if (!mediaBar_) return;
    const bool show = media_.is_object() && !pj::boolean(media_, "logo");
    mediaBar_->setVisible(show);
    if (!show) return;
    const bool video = engine_->isVideo();
    mediaProg_->setVisible(video);
    mediaTime_->setVisible(video);
    const double d = engine_->duration(), p = engine_->position();
    if (!video || d <= 0) return;
    mediaProg_->setValue(int(1000 * p / d));
    mediaTime_->setText(QString::fromUtf8("−") + StageTimer::format((long long)std::max(0.0, std::ceil(d - p))));
}

void ControlWindow::renderClearGroups() {
    if (!clearGroupsLayout_) return;
    while (QLayoutItem *i = clearGroupsLayout_->takeAt(0)) {
        if (i->widget()) { i->widget()->hide(); i->widget()->deleteLater(); }
        delete i;
    }
    for (const auto &g : pj::at(S(), "clearGroups")) {
        QStringList tip;
        for (const auto &l : pj::at(g, "layers")) tip << clearName(pj::toQString(l));
        auto *b = Style::button(pj::str(g, "name").replace('&', "&&"), tip.join(" + "), clearGroupsBox_);
        const QString id = pj::str(g, "id");
        connect(b, &QPushButton::clicked, this, [this, id] {
            const Json *g2 = pj::findById(pj::at(S(), "clearGroups"), ss(id));
            if (!g2) return;
            const Json grp = *g2;
            bool slide = false;
            for (const auto &l : pj::at(grp, "layers")) {
                runClear(pj::toQString(l), QString());
                if (pj::toQString(l) == "slide") slide = true;
            }
            if (slide) {
                liveKey_.clear();
                liveIdx_ = -1;
                markLive();
            }
            Style::toast(this, t("Cleared") + ": " + pj::str(grp, "name"));
        });
        const int n = clearGroupsLayout_->count();
        clearGroupsLayout_->addWidget(b, n / 2, n % 2);
    }
    auto *e = Style::iconButton(QString::fromUtf8("✎"), t(QString::fromUtf8("Edit clear groups…")), clearGroupsBox_);
    connect(e, &QPushButton::clicked, this, &ControlWindow::openClearGroups);
    const int n = clearGroupsLayout_->count();
    clearGroupsLayout_->addWidget(e, n / 2, n % 2, Qt::AlignLeft);
}

void ControlWindow::setPreviewScreen(const QString &which) {
    const bool stage = which == "stage";
    S()["previewScreen"] = ss(stage ? "stage" : "audience");
    saveSoon();
    if (!preview_) return;
    preview_->setVisible(!stage);
    stagePreview_->setVisible(stage);
    btnPvScreen_->setText(t(stage ? "Stage" : "Audience") + QString::fromUtf8(" ▾"));
    if (stage) {
        updatePreviewScreen();
        stagePrevTick_.start();
    } else stagePrevTick_.stop();
}

void ControlWindow::updatePreviewScreen() {
    if (!stagePreview_ || !stagePreview_->isVisible()) return;
    const int w = std::max(200, stagePreview_->width() - 2);
    const QSize sz(w, w * 9 / 16);
    stagePreview_->setFixedHeight(sz.height() + 2);
    const QImage img = screens_->stagePreview(sz * stagePreview_->devicePixelRatioF());
    QPixmap pm = QPixmap::fromImage(img);
    pm.setDevicePixelRatio(stagePreview_->devicePixelRatioF());
    stagePreview_->setPixmap(pm);
}

void ControlWindow::paintScreenToggles() {
    auto paint = [](QPushButton *b, const QString &name, bool on) {
        if (!b) return;
        b->setText(QString::fromUtf8(on ? "● " : "○ ") + name + "  " + (on ? t("On") : t("Off")));
        b->setStyleSheet(on ? "QPushButton { color:#ffffff; background:#1f7a3a; border:1px solid #2fa152; }"
                            : "QPushButton { color:#c3cad5; }");
    };
    paint(btnAudOn_, t("Audience"), outputOpen_);
    paint(btnStgOn_, t("Stage"), stageOpen_);
}
