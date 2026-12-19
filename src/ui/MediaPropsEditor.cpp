#include "MediaPropsEditor.h"

#include "Style.h"
#include "core/I18n.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPushButton>
#include <QSlider>
#include <QStyle>
#include <QVBoxLayout>
#include <cmath>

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

void MediaPropsEditor::set(const char *key, const Json &v) {
    if (filling_) return;
    P_[key] = v;
    load();
    emit changed();
}

void MediaPropsEditor::load() {
    filling_ = true;
    for (auto &f : loaders_) f();
    filling_ = false;
}

void MediaPropsEditor::setProps(const Json &props, bool isVideo) {
    P_ = props.is_object() ? props : Json::object();
    if (videoForm_) videoForm_->setVisible(isVideo);
    if (notVideo_) notVideo_->setVisible(!isVideo);
    load();
}

QWidget *MediaPropsEditor::slider(QWidget *parent, const char *k, double mn, double mx, double step, bool withNum) {
    auto *w = new QWidget(parent);
    auto *h = new QHBoxLayout(w);
    h->setContentsMargins(0, 0, 0, 0);
    auto *s = new QSlider(Qt::Horizontal, w);
    s->setObjectName(QString("mp_") + k);
    s->setRange(0, int(std::round((mx - mn) / step)));
    h->addWidget(s, 1);
    QDoubleSpinBox *sp = nullptr;
    if (withNum) {
        sp = new QDoubleSpinBox(w);
        sp->setObjectName(QString("mpn_") + k);
        sp->setRange(mn, mx);
        sp->setSingleStep(step);
        sp->setDecimals(step < 1 ? 1 : 0);
        sp->setFixedWidth(70);
        sp->setKeyboardTracking(false);
        h->addWidget(sp);
        connect(sp, &QDoubleSpinBox::valueChanged, this, [this, k](double x) { set(k, x); });
    }
    connect(s, &QSlider::valueChanged, this, [this, k, mn, step](int x) { set(k, mn + x * step); });
    loaders_.push_back([this, s, sp, k, mn, step] {
        const double val = pj::num(P_, k);
        QSignalBlocker b(s);
        s->setValue(int(std::round((val - mn) / step)));
        if (sp) {
            QSignalBlocker b2(sp);
            sp->setValue(val);
        }
    });
    return w;
}

QWidget *MediaPropsEditor::numBox(QWidget *parent, const char *k, double mn, double mx, double step) {
    auto *sp = new QDoubleSpinBox(parent);
    sp->setRange(mn, mx);
    sp->setSingleStep(step);
    sp->setDecimals(1);
    sp->setKeyboardTracking(false);
    connect(sp, &QDoubleSpinBox::valueChanged, this, [this, k](double x) { set(k, x); });
    loaders_.push_back([this, sp, k] {
        QSignalBlocker b(sp);
        sp->setValue(pj::num(P_, k));
    });
    return sp;
}

QWidget *MediaPropsEditor::combo(QWidget *parent, const char *k, const std::vector<std::pair<QString, const char *>> &opts, bool numeric) {
    auto *c = new QComboBox(parent);
    c->setObjectName(QString("mp_") + k);
    for (const auto &[val, l] : opts) c->addItem(t(QString::fromUtf8(l)), val);
    connect(c, &QComboBox::activated, this, [this, c, k, numeric] {
        const QString s = c->currentData().toString();
        set(k, numeric ? Json(s.toDouble()) : Json(ss(s)));
    });
    loaders_.push_back([this, c, k, numeric] {
        QSignalBlocker b(c);
        const QString s = numeric ? QString::number(pj::num(P_, k)) : pj::str(P_, k);
        c->setCurrentIndex(std::max(0, c->findData(s)));
    });
    return c;
}

MediaPropsEditor::MediaPropsEditor(QWidget *parent) : QTabWidget(parent) {
    setMinimumWidth(360);

    // Size
    auto *size = new QWidget;
    auto *sf = new QFormLayout(size);
    sf->addRow("<b>" + t("Scaling") + "</b>",
               combo(size, "fit", {{"contain", "Fit (show it all)"}, {"cover", "Fill (crop to screen)"}, {"fill", "Stretch"}, {"none", "Actual size"}}, false));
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
            connect(b, &QPushButton::clicked, this, [this, key] { set(key, !pj::boolean(P_, key)); });
            loaders_.push_back([this, b, key] {
                b->setProperty("on", pj::boolean(P_, key));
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
        connect(b, &QPushButton::clicked, this, [this] {
            QColor c = QColorDialog::getColor(QColor(pj::str(P_, "bg", "#000000")), this);
            if (c.isValid()) set("bg", ss(c.name()));
        });
        loaders_.push_back([this, b] { b->setStyleSheet("background:" + pj::str(P_, "bg", "#000000") + "; border:1px solid #555;"); });
        auto *w = new QWidget(size);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        h->addWidget(b);
        h->addWidget(new QLabel(t("Behind the media"), w));
        h->addStretch(1);
        sf->addRow("<b>" + t("Screen color") + "</b>", w);
    }
    addTab(size, t("Size"));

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
            connect(b, &QPushButton::clicked, this, [this, pv] {
                for (auto it = pv.begin(); it != pv.end(); ++it) P_[it.key()] = it.value();
                load();
                emit changed();
            });
            g->addWidget(b, k / 3, k % 3);
            ++k;
        }
        cf->addRow(w);
    }
    addTab(col, t("Color"));

    // Video & audio
    auto *pv = new QWidget;
    auto *outer = new QVBoxLayout(pv);
    notVideo_ = new QLabel(t("These settings are for videos."), pv);
    notVideo_->setProperty("hint", true);
    outer->addWidget(notVideo_);
    videoForm_ = new QWidget(pv);
    outer->addWidget(videoForm_);
    outer->addStretch(1);
    auto *pf = new QFormLayout(videoForm_);
    pf->setContentsMargins(0, 0, 0, 0);
    auto *mute = new QCheckBox(t("Mute"), videoForm_);
    mute->setObjectName("mp_mute");
    connect(mute, &QCheckBox::toggled, this, [this](bool on) { set("mute", on); });
    loaders_.push_back([this, mute] {
        QSignalBlocker b(mute);
        mute->setChecked(pj::boolean(P_, "mute"));
    });
    pf->addRow("<b>" + t("Audio") + "</b>", mute);
    auto *volW = new QWidget(videoForm_);
    auto *vh = new QHBoxLayout(volW);
    vh->setContentsMargins(0, 0, 0, 0);
    vh->addWidget(slider(volW, "volume", 0, 1, 0.01, false), 1);
    auto *volL = new QLabel(volW);
    vh->addWidget(volL);
    loaders_.push_back([this, volL] { volL->setText(QString::number(int(std::round(pj::num(P_, "volume", 1) * 100))) + "%"); });
    pf->addRow("<b>" + t("Volume") + "</b>", volW);
    pf->addRow("<b>" + t("Speed") + "</b>",
               combo(videoForm_, "rate", {{"0.25", "0.25×"}, {"0.5", "0.5×"}, {"0.75", "0.75×"}, {"1", "1× (normal)"}, {"1.25", "1.25×"}, {"1.5", "1.5×"}, {"2", "2×"}}, true));
    for (auto [k, label, ph] : {std::tuple{"in", "Start at", "0:00"}, std::tuple{"out", "End at", "end"}}) {
        auto *w = new QWidget(videoForm_);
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
        connect(e, &QLineEdit::editingFinished, this, [this, e, key] { set(key, std::max(0.0, parseSec(e->text()))); });
        connect(mark, &QPushButton::clicked, this, [this, key] {
            if (position_) set(key, std::round(position_() * 10) / 10);
        });
        loaders_.push_back([this, e, mark, key] {
            if (!e->hasFocus()) e->setText(fmtSec(pj::num(P_, key)));
            mark->setVisible(bool(position_));
        });
        pf->addRow("<b>" + t(label) + "</b>", w);
    }
    pf->addRow("<b>" + t("When it ends") + "</b>",
               combo(videoForm_, "endAction", {{"hold", "Stay on the last frame"}, {"loop", "Loop"}, {"clear", "Clear the media"}}, false));
    addTab(pv, Style::amp(t("Video & Audio")));
}
