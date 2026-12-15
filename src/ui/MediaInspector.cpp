// Media Inspector: size, colour and playback settings of a picture or video.
// Properties live on the media file in its folder (file.props), so a picture or video looks the
// same wherever it's used. Playlist items keep a copy as a fallback.
#include "ControlWindow.h"

#include "Style.h"
#include "core/I18n.h"
#include "render/MediaLayer.h"
#include "render/SlideRenderer.h"
#include "render/SlideView.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QSplitter>
#include <QStyle>
#include <QTabWidget>
#include <QVBoxLayout>

using I18n::t;

namespace {
QString fmtSec(double s) {
    if (s <= 0) return QString();
    return QString("%1:%2").arg(int(s) / 60).arg(std::fmod(s, 60.0), 4, 'f', 1, QChar('0'));
}
double parseSec(const QString &v) {
    if (v.trimmed().isEmpty()) return 0;
    const QStringList p = v.split(':');
    return p.size() > 1 ? p[0].toDouble() * 60 + p[1].toDouble() : p[0].toDouble();
}
const std::vector<std::pair<const char *, Json>> &presets() {
    static const std::vector<std::pair<const char *, Json>> p = {
        {"No effect", {{"brightness", 100}, {"contrast", 100}, {"saturate", 100}, {"hue", 0}, {"blur", 0}, {"grayscale", 0}, {"sepia", 0}, {"invert", 0}}},
        {"Dim (for text)", {{"brightness", 55}, {"contrast", 95}, {"saturate", 90}, {"blur", 0}}},
        {"Black & white", {{"grayscale", 100}, {"saturate", 100}, {"sepia", 0}}},
        {"Warm", {{"sepia", 25}, {"saturate", 115}, {"hue", -8}}},
        {"Cool", {{"hue", 12}, {"saturate", 90}, {"brightness", 98}}},
        {"Soft blur", {{"blur", 8}, {"brightness", 80}}}};
    return p;
}
}  // namespace

void ControlWindow::openMediaInspector(const Json &refIn) {
    Json ref = refIn;
    if (pj::boolean(ref, "live") && media_.is_object()) ref["fileId"] = pj::at(media_, "id");
    Json *folderJ = nullptr;
    Json *file = pj::truthy(pj::at(ref, "fileId")) ? findMediaFile(pj::str(ref, "fileId"), &folderJ) : nullptr;
    // a playlist media item (by id), else the live media as a loose item
    QString itemId;
    Json item;
    if (!file && pj::at(ref, "item").is_object()) {
        item = pj::at(ref, "item");
        itemId = pj::str(item, "id");
    }
    if (!file && item.is_null() && media_.is_object())
        item = {{"title", pj::at(media_, "name")}, {"path", pj::at(media_, "path")}, {"mediaType", pj::at(media_, "type")},
                {"props", pj::at(media_, "props")}, {"mode", pj::at(media_, "mode")}};
    if (!file && item.is_null()) { toast("Choose an image or video first."); return; }

    const QString fileId = file ? pj::str(*file, "id") : QString();
    const QString mode = file ? pj::str(*folderJ, "mode", "foreground") : pj::str(item, "mode", "foreground");
    const bool loop = file ? (mode == "background" || pj::boolean(*folderJ, "loop")) : pj::boolean(item, "loop");
    Json base = file ? *file : item;
    base["mode"] = ss(mode);
    base["loop"] = loop;
    Json P = SlideRenderer::mediaProps(base);
    const QString path = file ? pj::str(*file, "path") : pj::str(item, "path");
    const QString type = file ? pj::str(*file, "type") : pj::str(item, "mediaType", pj::str(item, "type"));
    const QString name = file ? pj::str(*file, "name") : pj::str(item, "title");
    Json media = {{"id", ss(file ? fileId : pj::str(item, "fileId", itemId))}, {"path", ss(path)}, {"type", ss(type)}, {"name", ss(name)}, {"mode", ss(mode)},
                  {"loop", loop}, {"stamp", "inspector"}};
    const bool isVideo = type == "video";

    // its own player, muted, so the preview never disturbs what's on the projector
    MediaEngine eng;
    eng.setMuted(true);
    auto mediaWithProps = [&] { Json m = media; m["props"] = P; return m; };
    eng.setMedia(mediaWithProps(), 0);
    eng.setBackground(pj::at(S(), "background"));

    QDialog d(this);
    d.setWindowTitle(t("Media Inspector"));
    d.resize(1100, 640);
    auto *v = new QVBoxLayout(&d);
    auto *head = new QHBoxLayout;
    auto *h2 = new QLabel(t("Media Inspector"), &d);
    h2->setStyleSheet("font-size:14pt; font-weight:700;");
    auto *nmL = new QLabel(name, &d);
    nmL->setProperty("hint", true);
    auto *reset = Style::button(t("Reset"), QString(), &d);
    auto *done = Style::button(t("Done"), QString(), &d, true);
    head->addWidget(h2);
    head->addWidget(nmL);
    head->addStretch(1);
    head->addWidget(reset);
    head->addWidget(done);
    v->addLayout(head);
    auto *split = new QSplitter(Qt::Horizontal, &d);
    v->addWidget(split, 1);

    auto *left = new QWidget(split);
    auto *lv = new QVBoxLayout(left);
    lv->setContentsMargins(0, 0, 0, 0);
    auto *view = new SlideView(&eng, left);
    view->setInstant(true);
    Json vs = previewSettings();
    vs["transition"] = 0;
    view->setSettings(vs);
    // show the live slide text over backgrounds so you can judge readability
    Json pl = mode == "background" && !pj::str(lastPayload_, "text").isEmpty() ? lastPayload_ : Json{{"text", ""}};
    pl["black"] = false;
    pl["hideText"] = false;
    view->showPayload(pl);
    lv->addWidget(view, 1);
    auto *playRow = new QHBoxLayout;
    auto *restart = Style::iconButton(QString::fromUtf8("⏮"), t("Restart video"), left);
    auto *play = Style::iconButton(QString::fromUtf8("⏯"), t("Pause / play video"), left);
    auto *time = new QLabel(left);
    time->setProperty("hint", true);
    playRow->addWidget(restart);
    playRow->addWidget(play);
    playRow->addWidget(time);
    playRow->addStretch(1);
    auto *playW = new QWidget(left);
    playW->setLayout(playRow);
    playW->setVisible(isVideo);
    lv->addWidget(playW);
    auto *lh = new QLabel(t("Changes apply live if this media is on screen.") + (isVideo ? " " + t("The preview here is muted.") : QString()), left);
    lh->setProperty("hint", true);
    lv->addWidget(lh);
    split->addWidget(left);
    connect(restart, &QPushButton::clicked, &d, [&eng] { eng.control("restart"); });
    connect(play, &QPushButton::clicked, &d, [&eng] { eng.control("toggle"); });
    QTimer clock;
    clock.setInterval(200);
    connect(&clock, &QTimer::timeout, &d, [&] {
        time->setText((fmtSec(eng.position()).isEmpty() ? QString("0:00.0") : fmtSec(eng.position())) + " / " + fmtSec(eng.duration()));
    });
    if (isVideo) clock.start();

    auto *tabs = new QTabWidget(split);
    tabs->setMinimumWidth(360);
    split->addWidget(tabs);
    split->setStretchFactor(0, 1);
    split->setSizes({700, 380});

    std::vector<std::function<void()>> loaders;
    bool filling = false;
    std::function<void()> changedFn;
    auto setP = [&](const char *k, const Json &val) {
        if (filling) return;
        P[k] = val;
        changedFn();
    };
    auto slider = [&](QWidget *parent, const char *k, double mn, double mx, double step, bool withNum) {
        auto *w = new QWidget(parent);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        auto *s = new QSlider(Qt::Horizontal, w);
        s->setRange(0, int(std::round((mx - mn) / step)));
        h->addWidget(s, 1);
        QDoubleSpinBox *sp = nullptr;
        if (withNum) {
            sp = new QDoubleSpinBox(w);
            sp->setRange(mn, mx);
            sp->setSingleStep(step);
            sp->setDecimals(step < 1 ? 1 : 0);
            sp->setFixedWidth(70);
            sp->setKeyboardTracking(false);
            h->addWidget(sp);
            connect(sp, &QDoubleSpinBox::valueChanged, &d, [&, k](double x) { setP(k, x); });
        }
        connect(s, &QSlider::valueChanged, &d, [&, k, mn, step](int x) { setP(k, mn + x * step); });
        loaders.push_back([&, s, sp, k, mn, step] {
            const double val = pj::num(P, k);
            QSignalBlocker b(s);
            s->setValue(int(std::round((val - mn) / step)));
            if (sp) { QSignalBlocker b2(sp); sp->setValue(val); }
        });
        return w;
    };
    auto numBox = [&](QWidget *parent, const char *k, double mn, double mx, double step) {
        auto *sp = new QDoubleSpinBox(parent);
        sp->setRange(mn, mx);
        sp->setSingleStep(step);
        sp->setDecimals(1);
        sp->setKeyboardTracking(false);
        connect(sp, &QDoubleSpinBox::valueChanged, &d, [&, k](double x) { setP(k, x); });
        loaders.push_back([&, sp, k] { QSignalBlocker b(sp); sp->setValue(pj::num(P, k)); });
        return sp;
    };
    auto combo = [&](QWidget *parent, const char *k, const std::vector<std::pair<QString, const char *>> &opts, bool numeric) {
        auto *c = new QComboBox(parent);
        for (const auto &[val, l] : opts) c->addItem(t(QString::fromUtf8(l)), val);
        connect(c, &QComboBox::activated, &d, [&, c, k, numeric] {
            const QString s = c->currentData().toString();
            setP(k, numeric ? Json(s.toDouble()) : Json(ss(s)));
        });
        loaders.push_back([&, c, k, numeric] {
            QSignalBlocker b(c);
            const QString s = numeric ? QString::number(pj::num(P, k)) : pj::str(P, k);
            c->setCurrentIndex(std::max(0, c->findData(s)));
        });
        return c;
    };

    // Size
    auto *size = new QWidget;
    auto *sf = new QFormLayout(size);
    sf->addRow("<b>" + t("Scaling") + "</b>", combo(size, "fit", {{"contain", "Fit (show it all)"}, {"cover", "Fill (crop to screen)"}, {"fill", "Stretch"}, {"none", "Actual size"}}, false));
    sf->addRow("<b>" + t("Zoom") + " %</b>", slider(size, "scale", 10, 400, 1, true));
    {
        auto *w = new QWidget(size);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(new QLabel("X %", w));
        h->addWidget(numBox(w, "x", -200, 200, 0.5));
        h->addWidget(new QLabel("Y %", w));
        h->addWidget(numBox(w, "y", -200, 200, 0.5));
        sf->addRow("<b>" + t("Position") + "</b>", w);
    }
    sf->addRow(QString::fromUtf8("<b>") + t("Rotation") + QString::fromUtf8(" °</b>"), slider(size, "rotation", -180, 180, 1, true));
    {
        auto *w = new QWidget(size);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        for (auto [k, label] : {std::pair{"flipH", "⇋ Horizontal"}, std::pair{"flipV", "⇵ Vertical"}}) {
            auto *b = Style::button(t(QString::fromUtf8(label)), QString(), w);
            const char *key = k;
            connect(b, &QPushButton::clicked, &d, [&, key] { setP(key, !pj::boolean(P, key)); });
            loaders.push_back([&, b, key] {
                b->setProperty("on", pj::boolean(P, key));
                b->style()->unpolish(b);
                b->style()->polish(b);
            });
            h->addWidget(b);
        }
        h->addStretch(1);
        sf->addRow("<b>" + t("Flip") + "</b>", w);
    }
    sf->addRow("<b>" + t("Opacity") + "</b>", slider(size, "opacity", 0, 1, 0.01, false));
    {
        auto *b = new QPushButton(size);
        b->setFixedSize(48, 22);
        connect(b, &QPushButton::clicked, &d, [&, b] {
            QColor c = QColorDialog::getColor(QColor(pj::str(P, "bg", "#000000")), &d);
            if (c.isValid()) setP("bg", ss(c.name()));
        });
        loaders.push_back([&, b] { b->setStyleSheet("background:" + pj::str(P, "bg", "#000000") + "; border:1px solid #555;"); });
        auto *w = new QWidget(size);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(b);
        h->addWidget(new QLabel(t("Behind the media"), w));
        h->addStretch(1);
        sf->addRow("<b>" + t("Screen color") + "</b>", w);
    }
    tabs->addTab(size, t("Size"));

    // Color
    auto *col = new QWidget;
    auto *cf = new QFormLayout(col);
    cf->addRow(t("Brightness"), slider(col, "brightness", 0, 200, 1, true));
    cf->addRow(t("Contrast"), slider(col, "contrast", 0, 200, 1, true));
    cf->addRow(t("Saturation"), slider(col, "saturate", 0, 300, 1, true));
    cf->addRow(t("Hue"), slider(col, "hue", -180, 180, 1, true));
    cf->addRow(t("Blur"), slider(col, "blur", 0, 40, 0.5, true));
    cf->addRow(Style::amp(t("Black & white")), slider(col, "grayscale", 0, 100, 1, true));
    cf->addRow(t("Sepia"), slider(col, "sepia", 0, 100, 1, true));
    cf->addRow(t("Invert"), slider(col, "invert", 0, 100, 1, true));
    {
        auto *w = new QWidget(col);
        auto *g = new QGridLayout(w);
        g->setContentsMargins(0, 8, 0, 0);
        int k = 0;
        for (const auto &[label, vals] : presets()) {
            auto *b = Style::button(Style::amp(t(QString::fromUtf8(label))), QString(), w);
            const Json pv = vals;
            connect(b, &QPushButton::clicked, &d, [&, pv] {
                for (auto it = pv.begin(); it != pv.end(); ++it) P[it.key()] = it.value();
                changedFn();
            });
            g->addWidget(b, k / 3, k % 3);
            ++k;
        }
        cf->addRow(w);
    }
    tabs->addTab(col, t("Color"));

    // Video & audio
    auto *pv = new QWidget;
    auto *pf = new QFormLayout(pv);
    if (!isVideo) {
        auto *n = new QLabel(t("These settings are for videos."), pv);
        n->setProperty("hint", true);
        pf->addRow(n);
    } else {
        auto *mute = new QCheckBox(t("Mute"), pv);
        connect(mute, &QCheckBox::toggled, &d, [&](bool on) { setP("mute", on); });
        loaders.push_back([&, mute] { QSignalBlocker b(mute); mute->setChecked(pj::boolean(P, "mute")); });
        pf->addRow("<b>" + t("Audio") + "</b>", mute);
        auto *volW = new QWidget(pv);
        auto *vh = new QHBoxLayout(volW);
        vh->setContentsMargins(0, 0, 0, 0);
        vh->addWidget(slider(volW, "volume", 0, 1, 0.01, false), 1);
        auto *volL = new QLabel(volW);
        vh->addWidget(volL);
        loaders.push_back([&, volL] { volL->setText(QString::number(int(std::round(pj::num(P, "volume", 1) * 100))) + "%"); });
        pf->addRow("<b>" + t("Volume") + "</b>", volW);
        pf->addRow("<b>" + t("Speed") + "</b>", combo(pv, "rate", {{"0.25", "0.25×"}, {"0.5", "0.5×"}, {"0.75", "0.75×"}, {"1", "1× (normal)"}, {"1.25", "1.25×"}, {"1.5", "1.5×"}, {"2", "2×"}}, true));
        for (auto [k, label, ph] : {std::tuple{"in", "Start at", "0:00"}, std::tuple{"out", "End at", "end"}}) {
            auto *w = new QWidget(pv);
            auto *h = new QHBoxLayout(w);
            h->setContentsMargins(0, 0, 0, 0);
            auto *e = new QLineEdit(w);
            e->setPlaceholderText(t(ph));
            e->setFixedWidth(90);
            auto *mark = Style::button(t("Set to current"), QString(), w);
            h->addWidget(e);
            h->addWidget(mark);
            h->addStretch(1);
            const char *key = k;
            connect(e, &QLineEdit::editingFinished, &d, [&, e, key] { setP(key, std::max(0.0, parseSec(e->text()))); });
            connect(mark, &QPushButton::clicked, &d, [&, key] { setP(key, std::round(eng.position() * 10) / 10); });
            loaders.push_back([&, e, key] { if (!e->hasFocus()) e->setText(fmtSec(pj::num(P, key))); });
            pf->addRow("<b>" + t(label) + "</b>", w);
        }
        pf->addRow("<b>" + t("When it ends") + "</b>", combo(pv, "endAction", {{"hold", "Stay on the last frame"}, {"loop", "Loop"}, {"clear", "Clear the media"}}, false));
    }
    tabs->addTab(pv, Style::amp(t("Video & Audio")));

    auto load = [&] {
        filling = true;
        for (auto &f : loaders) f();
        filling = false;
    };
    changedFn = [&] {
        eng.updateProps(P);
        const Json stored = P;
        if (file) {
            Json *f2 = findMediaFile(fileId);
            if (f2) (*f2)["props"] = stored;
            // keep playlist items that point at this file in step
            for (auto &pl2 : pj::arr(st(), "playlists"))
                for (auto &it : pj::arr(pl2, "items"))
                    if (pj::str(it, "type") == "media" && pj::str(it, "fileId") == fileId) it["props"] = stored;
        } else if (!itemId.isEmpty()) {
            for (auto &pl2 : pj::arr(st(), "playlists"))
                for (auto &it : pj::arr(pl2, "items"))
                    if (pj::str(it, "id") == itemId) it["props"] = stored;
        }
        saveSoon();
        // live? update the projector in place (no restart)
        if (media_.is_object() && pj::str(media_, "path") == path) {
            media_["props"] = stored;
            engine_->updateProps(stored);
            paintMediaBar();
        }
        load();
    };
    connect(reset, &QPushButton::clicked, &d, [&] {
        Json b2 = Json{{"mode", ss(mode)}};
        P = SlideRenderer::mediaProps(b2);
        changedFn();
    });
    connect(done, &QPushButton::clicked, &d, &QDialog::accept);
    load();
    d.exec();
    clock.stop();
    eng.setMedia(Json(), 0);
    if (drawer_ == "media") renderMedia();
    if (cur_.on && cur_.kind == "media") rebuildCur();
}
