#include "ThemeEditor.h"

#include "ControlWindow.h"
#include "Style.h"
#include "ThemeBrowser.h"
#include "core/I18n.h"
#include "core/Themes.h"
#include "render/MediaLayer.h"
#include "render/SlideRenderer.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDateTime>
#include <QDoubleSpinBox>
#include <QFileDialog>
#include <QFontComboBox>
#include <QPointer>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QScrollArea>
#include <QSlider>
#include <QSplitter>
#include <QTabWidget>
#include <QVBoxLayout>

#include "core/FontLibrary.h"

using I18n::t;

Json ThemeEditor::clip_;

namespace {
const char *kImageFilter = "Images (*.png *.jpg *.jpeg *.gif *.bmp *.webp);;All files (*)";
QString nm(const char *s) { return t(QString::fromUtf8(s)); }
}  // namespace

// =====================================================================================
// canvas: the slide picture with a box to drag and resize
// =====================================================================================
class EdCanvas : public QWidget {
public:
    explicit EdCanvas(ThemeEditor *ed, QWidget *parent) : QWidget(parent), ed_(ed) {
        setMinimumSize(420, 236);
        setMouseTracking(true);
        setFocusPolicy(Qt::ClickFocus);
        redraw_.setSingleShot(true);
        redraw_.setInterval(0);
        connect(&redraw_, &QTimer::timeout, this, [this] { img_ = QImage(); update(); });
    }
    void refresh() { redraw_.start(); }

protected:
    QRectF slideRect() const {
        const QSize d = ed_->dims();
        QSizeF s(d.width(), d.height());
        s.scale(QSizeF(width() - 16, height() - 16), Qt::KeepAspectRatio);
        return QRectF((width() - s.width()) / 2, (height() - s.height()) / 2, s.width(), s.height());
    }
    QRectF boxRect(const Json &box) const {
        const QRectF r = slideRect();
        return QRectF(r.x() + pj::num(box, "x") / 100 * r.width(), r.y() + pj::num(box, "y") / 100 * r.height(), pj::num(box, "w") / 100 * r.width(),
                      pj::num(box, "h") / 100 * r.height());
    }
    QString handleAt(QPointF p) const {
        const QRectF b = boxRect(pj::at(ed_->T(), "box"));
        const std::pair<const char *, QPointF> hs[] = {{"nw", b.topLeft()},    {"n", {b.center().x(), b.top()}},  {"ne", b.topRight()},
                                                       {"e", {b.right(), b.center().y()}}, {"se", b.bottomRight()}, {"s", {b.center().x(), b.bottom()}},
                                                       {"sw", b.bottomLeft()}, {"w", {b.left(), b.center().y()}}};
        for (const auto &[n, c] : hs)
            if (std::abs(p.x() - c.x()) <= 6 && std::abs(p.y() - c.y()) <= 6) return n;
        return b.contains(p) ? "move" : QString();
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#101317"));
        const QRectF r = slideRect();
        const qreal dpr = devicePixelRatioF();
        const QSize want = (r.size() * dpr).toSize();
        if (img_.isNull() || img_.size() != want) {
            img_ = ed_->renderCanvas(want);
            img_.setDevicePixelRatio(dpr);
        }
        p.drawImage(r.topLeft(), img_);
        p.setPen(QPen(QColor("#2a2f37"), 1));
        p.drawRect(r.adjusted(-0.5, -0.5, 0.5, 0.5));
        // guides
        p.setPen(QPen(QColor("#ff3dbd"), 1));
        if (guideX_) p.drawLine(QPointF(r.center().x(), r.top()), QPointF(r.center().x(), r.bottom()));
        if (guideY_) p.drawLine(QPointF(r.left(), r.center().y()), QPointF(r.right(), r.center().y()));
        // selection
        const Json &box = pj::at(ed_->T(), "box");
        const QRectF b = boxRect(box);
        p.save();
        const double rot = pj::num(box, "rotation");
        if (rot) {
            p.translate(b.center());
            p.rotate(rot);
            p.translate(-b.center());
        }
        p.setPen(QPen(QColor("#fdc906"), 1.5, Qt::DashLine));
        p.setBrush(Qt::NoBrush);
        p.drawRect(b);
        p.restore();
        p.setPen(QPen(QColor("#011f53"), 1));
        p.setBrush(QColor("#fdc906"));
        for (QPointF c : {b.topLeft(), QPointF(b.center().x(), b.top()), b.topRight(), QPointF(b.right(), b.center().y()), b.bottomRight(),
                          QPointF(b.center().x(), b.bottom()), b.bottomLeft(), QPointF(b.left(), b.center().y())})
            p.drawRect(QRectF(c.x() - 4, c.y() - 4, 8, 8));
    }
    void mousePressEvent(QMouseEvent *e) override {
        if (e->button() != Qt::LeftButton) return;
        QString h = handleAt(e->position());
        if (h.isEmpty()) {
            // click an object to select it (top-most first), then drag it straight away
            const QRectF r = slideRect();
            const double px = (e->position().x() - r.x()) / r.width() * 100, py = (e->position().y() - r.y()) / r.height() * 100;
            const Json &L = ed_->layers();
            for (int i = int(L.size()) - 1; i >= 0; --i) {
                const QString id = pj::str(L[i], "id");
                const Json &b = pj::at(id == "main" ? ed_->T() : L[i], "box");
                if (id == "main" && ed_->selected() != "main") continue;   // checked below with the theme's box
                if (pj::at(b, "visible") == Json(false)) continue;
                if (px >= pj::num(b, "x") && px <= pj::num(b, "x") + pj::num(b, "w") && py >= pj::num(b, "y") && py <= pj::num(b, "y") + pj::num(b, "h")) {
                    ed_->select(id);
                    h = "move";
                    break;
                }
            }
            if (h.isEmpty()) {
                // the slide text, when another object is selected
                ed_->select("main");
                const Json &b = pj::at(ed_->T(), "box");
                if (px >= pj::num(b, "x") && px <= pj::num(b, "x") + pj::num(b, "w") && py >= pj::num(b, "y") && py <= pj::num(b, "y") + pj::num(b, "h")) h = "move";
            }
            if (h.isEmpty()) return;
        }
        drag_ = h;
        start_ = pj::at(ed_->T(), "box");
        from_ = e->position();
    }
    void mouseMoveEvent(QMouseEvent *e) override {
        if (drag_.isEmpty()) {
            const QString h = handleAt(e->position());
            static const QHash<QString, Qt::CursorShape> cur = {{"nw", Qt::SizeFDiagCursor}, {"se", Qt::SizeFDiagCursor}, {"ne", Qt::SizeBDiagCursor},
                                                                {"sw", Qt::SizeBDiagCursor}, {"n", Qt::SizeVerCursor},    {"s", Qt::SizeVerCursor},
                                                                {"e", Qt::SizeHorCursor},    {"w", Qt::SizeHorCursor},    {"move", Qt::SizeAllCursor}};
            setCursor(cur.value(h, Qt::ArrowCursor));
            return;
        }
        const QRectF r = slideRect();
        const double dx = (e->position().x() - from_.x()) / r.width() * 100, dy = (e->position().y() - from_.y()) / r.height() * 100;
        Json &b = ed_->T()["box"];
        double x = pj::num(start_, "x"), y = pj::num(start_, "y"), w = pj::num(start_, "w"), h = pj::num(start_, "h");
        const double sx0 = x, sy0 = y, sw = w, sh = h;
        if (drag_ == "move") { x += dx; y += dy; }
        if (drag_.contains('e')) w = std::max(2.0, sw + dx);
        if (drag_.contains('s')) h = std::max(2.0, sh + dy);
        if (drag_.contains('w')) { w = std::max(2.0, sw - dx); x = sx0 + sw - w; }
        if (drag_.contains('n')) { h = std::max(2.0, sh - dy); y = sy0 + sh - h; }
        if (lock_ && drag_ != "move" && drag_.size() == 2) {
            const QSize d = ed_->dims();
            const double ratio = (sw * d.width()) / (sh * d.height());
            h = (w * d.width() / ratio) / d.height();
            if (drag_.contains('n')) y = sy0 + sh - h;
        }
        guideX_ = guideY_ = false;
        if (!(e->modifiers() & Qt::ShiftModifier) && drag_ == "move") {
            const double T = 0.8;
            if (std::abs(x + w / 2 - 50) < T) { x = 50 - w / 2; guideX_ = true; }
            else if (std::abs(x) < T) x = 0;
            else if (std::abs(x + w - 100) < T) x = 100 - w;
            if (std::abs(y + h / 2 - 50) < T) { y = 50 - h / 2; guideY_ = true; }
            else if (std::abs(y) < T) y = 0;
            else if (std::abs(y + h - 100) < T) y = 100 - h;
        }
        b["x"] = x;
        b["y"] = y;
        b["w"] = w;
        b["h"] = h;
        ed_->changed(true);
    }
    void mouseReleaseEvent(QMouseEvent *) override {
        drag_.clear();
        guideX_ = guideY_ = false;
        update();
    }
    void resizeEvent(QResizeEvent *) override { img_ = QImage(); }

public:
    bool lock_ = false;

private:
    ThemeEditor *ed_;
    QImage img_;
    QString drag_;
    Json start_;
    QPointF from_;
    bool guideX_ = false, guideY_ = false;
    QTimer redraw_;
};

// =====================================================================================
// the editor
// =====================================================================================
ThemeEditor::ThemeEditor(ControlWindow *w, std::vector<Scope> scopes, const QString &scope, const Json &sample, int sampleIdx, bool textTab)
    : QDialog(w), w_(w), scope_(scope), sample_(sample), sampleIdx_(sampleIdx) {
    setWindowTitle(t("Shape & Text"));
    setWindowFlag(Qt::WindowMaximizeButtonHint);
    Style::fitToScreen(this, 1320, 800);
    commitTimer_.setSingleShot(true);
    commitTimer_.setInterval(120);
    connect(&commitTimer_, &QTimer::timeout, this, &ThemeEditor::commit);

    auto *v = new QVBoxLayout(this);
    // ----- head -----
    auto *head = new QHBoxLayout;
    auto *h2 = new QLabel(t("Shape & Text"), this);
    h2->setStyleSheet("font-size:14pt; font-weight:700;");
    scopeBox_ = new QComboBox(this);
    scopeBox_->setToolTip(t("What this style applies to"));
    for (const Scope &s : scopes) scopeBox_->addItem(s.label, s.id);
    scopeBox_->setCurrentIndex(std::max(0, scopeBox_->findData(scope)));
    preset_ = new QComboBox(this);
    preset_->setToolTip(t("Start from a layout"));
    preset_->addItem(t(QString::fromUtf8("Layout presets…")), QString());
    for (const auto &[k, p] : Themes::presets()) preset_->addItem(t(pj::str(p, "label")), qs(k));
    auto *copy = Style::button(t("Copy Style"), QString(), this);
    auto *paste = Style::button(t("Paste Style"), QString(), this);
    auto *reset = Style::button(t("Reset"), t("Back to the default theme"), this);
    auto *doneB = Style::button(t("Done"), QString(), this, true);
    head->addWidget(h2);
    head->addWidget(scopeBox_);
    head->addWidget(preset_);
    head->addStretch(1);
    head->addWidget(copy);
    head->addWidget(paste);
    head->addWidget(reset);
    head->addWidget(doneB);
    v->addLayout(head);

    auto *split = new QSplitter(Qt::Horizontal, this);
    v->addWidget(split, 1);

    // ----- objects -----
    auto *objW = new QWidget(split);
    objW->setMinimumWidth(240);
    auto *ov = new QVBoxLayout(objW);
    ov->setContentsMargins(0, 0, 6, 0);
    auto *oh = new QHBoxLayout;
    auto *ol = new QLabel(t("Objects").toUpper(), objW);
    ol->setProperty("sublabel", true);
    auto *addT = Style::button(QString::fromUtf8("＋ T"), t("Add a text object"), objW);
    auto *addS = Style::button(QString::fromUtf8("＋ ▭"), t("Add a shape"), objW);
    auto *addI = Style::button(QString::fromUtf8("＋ 🖼"), t("Add an image"), objW);
    oh->addWidget(ol);
    oh->addStretch(1);
    oh->addWidget(addT);
    oh->addWidget(addS);
    oh->addWidget(addI);
    ov->addLayout(oh);
    objList_ = new QListWidget(objW);
    ov->addWidget(objList_, 1);
    auto *ot = new QHBoxLayout;
    auto *up = Style::iconButton(QString::fromUtf8("▲"), t("Bring forward"), objW);
    auto *down = Style::iconButton(QString::fromUtf8("▼"), t("Send backward"), objW);
    objDup_ = Style::iconButton(QString::fromUtf8("⧉"), t("Duplicate"), objW);
    objDel_ = Style::iconButton(QString::fromUtf8("🗑"), t("Delete object"), objW);
    for (auto *b : {up, down, objDup_, objDel_}) ot->addWidget(b);
    ot->addStretch(1);
    ov->addLayout(ot);
    thisSlide_ = new QCheckBox(t("Only on this slide"), objW);
    ov->addWidget(thisSlide_);
    auto *oHint = new QLabel(t(QString::fromUtf8("Top of the list is in front. “Slide text” is the song or Bible text.")), objW);
    oHint->setProperty("hint", true);
    oHint->setWordWrap(true);
    ov->addWidget(oHint);
    split->addWidget(objW);

    // ----- canvas -----
    auto *cw = new QWidget(split);
    auto *cv = new QVBoxLayout(cw);
    cv->setContentsMargins(0, 0, 0, 0);
    canvas_ = new EdCanvas(this, cw);
    cv->addWidget(canvas_, 1);
    auto *cHint = new QLabel(t("Drag the box to move it, drag a corner to resize. Hold Shift to turn off snapping. Arrow keys nudge it."), cw);
    cHint->setProperty("hint", true);
    cHint->setWordWrap(true);
    cv->addWidget(cHint);
    split->addWidget(cw);

    // ----- inspector -----
    tabs_ = new QTabWidget(split);
    tabs_->setMinimumWidth(420);
    split->addWidget(tabs_);
    split->setStretchFactor(1, 1);
    split->setSizes({220, 700, 360});

    // binding helpers -------------------------------------------------------------
    auto tag = [this](const QString &t2, QWidget *wd) { tagged_.push_back({t2, wd}); return wd; };
    auto setVal = [this](const std::string &key, const Json &val) {
        if (filling_) return;
        pj::setPath(T(), key, val);
        // a cut out needs a filled shape to cut from
        if (key == "text.fillMode" && val == "cutout" && !pj::boolean(pj::at(T(), "box").value("fill", Json::object()), "on")) {
            pj::setPath(T(), "box.fill.on", true);
            pj::setPath(T(), "box.fill.alpha", 1.0);
        }
        if (key == "content" || key == "box.visible") renderObjects();
        changed(key == "text.fillMode" || key.rfind("box.", 0) == 0);
    };
    auto pxDim = [this](char px) { return px == 'W' ? dims().width() : dims().height(); };
    auto num = [this, setVal, pxDim](const std::string &key, double mn, double mx, double step, char px, QWidget *parent) {
        auto *sp = new QDoubleSpinBox(parent);
        sp->setRange(px ? -100000 : mn, px ? 100000 : mx);
        sp->setSingleStep(step);
        sp->setDecimals(step < 1 ? 2 : 0);
        sp->setKeyboardTracking(false);
        sp->setMaximumWidth(84);
        binds_.push_back({key, [this, sp, key, px, pxDim] {
                              double v = pj::toNumber(pj::path(T(), key));
                              if (px) v = std::round(v / 100 * pxDim(px));
                              QSignalBlocker b(sp);
                              sp->setValue(v);
                          }});
        connect(sp, &QDoubleSpinBox::valueChanged, this, [this, sp, key, px, setVal, pxDim](double val) {
            if (filling_) return;
            if (px) {
                const double pct = val / pxDim(px) * 100;
                if (lock_ && (key == "box.w" || key == "box.h")) {
                    Json &b = T()["box"];
                    const QSize d = dims();
                    const double ratio = (pj::num(b, "w") * d.width()) / std::max(0.01, pj::num(b, "h") * d.height());
                    if (key == "box.w") b["h"] = (pct * d.width() / ratio) / d.height();
                    else b["w"] = (pct * d.height() * ratio) / d.width();
                }
                setVal(key, pct);
            } else setVal(key, val);
            (void)sp;
        });
        return sp;
    };
    auto slider = [this, setVal](const std::string &key, double mn, double mx, double step, QWidget *parent) {
        auto *s = new QSlider(Qt::Horizontal, parent);
        const int n = int(std::round((mx - mn) / step));
        s->setRange(0, n);
        binds_.push_back({key, [this, s, key, mn, step] {
                              QSignalBlocker b(s);
                              s->setValue(int(std::round((pj::toNumber(pj::path(T(), key)) - mn) / step)));
                          }});
        connect(s, &QSlider::valueChanged, this, [key, mn, step, setVal](int x) { setVal(key, mn + x * step); });
        return s;
    };
    auto check = [this, setVal](const std::string &key, const QString &label, QWidget *parent) {
        auto *c = new QCheckBox(label, parent);
        binds_.push_back({key, [this, c, key] {
                              QSignalBlocker b(c);
                              const Json &v = pj::path(T(), key);
                              c->setChecked(key == "box.visible" ? v != Json(false) : pj::truthy(v));
                          }});
        connect(c, &QCheckBox::toggled, this, [key, setVal](bool on) { setVal(key, on); });
        return c;
    };
    auto combo = [this, setVal](const std::string &key, const std::vector<std::pair<QString, const char *>> &opts, bool numeric, QWidget *parent) {
        auto *c = new QComboBox(parent);
        for (const auto &[val, label] : opts) c->addItem(nm(label), val);
        binds_.push_back({key, [this, c, key, numeric] {
                              QSignalBlocker b(c);
                              const Json &v = pj::path(T(), key);
                              QString s = numeric ? QString::number(pj::toNumber(v)) : pj::toQString(v);
                              c->setCurrentIndex(std::max(0, c->findData(s)));
                          }});
        connect(c, &QComboBox::activated, this, [c, key, numeric, setVal] {
            const QString s = c->currentData().toString();
            setVal(key, numeric ? Json(s.toDouble()) : Json(ss(s)));
        });
        return c;
    };
    auto color = [this, setVal](const std::string &key, QWidget *parent) {
        auto *b = new QPushButton(parent);
        b->setFixedSize(40, 22);
        binds_.push_back({key, [this, b, key] { b->setStyleSheet("background:" + pj::toQString(pj::path(T(), key), "#ffffff") + "; border:1px solid #555;"); }});
        connect(b, &QPushButton::clicked, this, [this, b, key, setVal] {
            QColor c = QColorDialog::getColor(QColor(pj::toQString(pj::path(T(), key), "#ffffff")), this);
            if (!c.isValid()) return;
            b->setStyleSheet("background:" + c.name() + "; border:1px solid #555;");
            setVal(key, ss(c.name()));
        });
        return b;
    };
    auto rowOf = [](QWidget *parent, std::initializer_list<QWidget *> ws, bool stretch = true) {
        auto *r = new QWidget(parent);
        auto *h = new QHBoxLayout(r);
        h->setContentsMargins(0, 0, 0, 0);
        h->setSpacing(6);
        for (QWidget *x : ws) h->addWidget(x);
        if (stretch) h->addStretch(1);
        return r;
    };
    auto lab = [](const QString &s, QWidget *p) { return new QLabel(s, p); };
    auto section = [this, check](const std::string &key, const QString &title, QWidget *parent, QFormLayout *&form) {
        auto *g = new QGroupBox(parent);
        auto *gv = new QVBoxLayout(g);
        gv->setContentsMargins(6, 4, 6, 6);
        QCheckBox *c = check(key, title, g);
        c->setStyleSheet("font-weight:600;");
        gv->addWidget(c);
        auto *body = new QWidget(g);
        form = new QFormLayout(body);
        form->setContentsMargins(18, 0, 0, 0);
        gv->addWidget(body);
        body->setVisible(c->isChecked());
        connect(c, &QCheckBox::toggled, body, &QWidget::setVisible);
        binds_.push_back({key, [this, body, key] { body->setVisible(pj::truthy(pj::path(T(), key))); }});
        return g;
    };

    // ----- Shape tab -----
    auto *shapeInner = new QWidget;
    auto *sv = new QVBoxLayout(shapeInner);
    sv->setSpacing(6);
    {
        objMedia_ = new QLineEdit(shapeInner);
        objMedia_->setReadOnly(true);
        objMedia_->setPlaceholderText(nm("Choose an image…"));
        auto *pick = Style::button(nm("Browse…"), QString(), shapeInner);
        connect(pick, &QPushButton::clicked, this, [this] {
            Json *o = selObject();
            if (!o) return;
            const QString f = QFileDialog::getOpenFileName(this, t("Image"), QString(), kImageFilter);
            if (f.isEmpty()) return;
            (*o)["media"] = ss(f);
            renderObjects();
            changed(true);
        });
        sv->addWidget(tag("objimg", rowOf(shapeInner, {lab(t("Image"), shapeInner), objMedia_, pick}, false)));
        sv->addWidget(tag("objimg", rowOf(shapeInner, {lab(t("Scaling"), shapeInner), combo("fit", {{"contain", "Fit"}, {"cover", "Fill"}, {"fill", "Stretch"}}, false, shapeInner)})));
        // align
        auto alignBtn = [this, shapeInner](const char *glyph, const char *tip, const QString &a) {
            auto *b = Style::iconButton(QString::fromUtf8(glyph), nm(tip), shapeInner);
            connect(b, &QPushButton::clicked, this, [this, a] {
                Json &bx = T()["box"];
                const double w = pj::num(bx, "w"), h = pj::num(bx, "h");
                if (a == "left") bx["x"] = 0;
                if (a == "right") bx["x"] = 100 - w;
                if (a == "hcenter") bx["x"] = (100 - w) / 2;
                if (a == "top") bx["y"] = 0;
                if (a == "bottom") bx["y"] = 100 - h;
                if (a == "vcenter") bx["y"] = (100 - h) / 2;
                if (a == "fill") { bx["x"] = 0; bx["y"] = 0; bx["w"] = 100; bx["h"] = 100; }
                changed(true);
            });
            return b;
        };
        sv->addWidget(rowOf(shapeInner, {alignBtn("⇤", "Align left", "left"), alignBtn("↔", "Centre horizontally", "hcenter"), alignBtn("⇥", "Align right", "right"),
                                         alignBtn("⤒", "Align top", "top"), alignBtn("↕", "Centre vertically", "vcenter"), alignBtn("⤓", "Align bottom", "bottom"),
                                         alignBtn("⛶", "Fill the screen", "fill")}));
        auto *f = new QFormLayout;
        f->addRow("<b>" + t("Position") + "</b>", rowOf(shapeInner, {lab("X", shapeInner), num("box.x", 0, 0, 1, 'W', shapeInner), lab("Y", shapeInner), num("box.y", 0, 0, 1, 'H', shapeInner)}));
        lockBtn_ = Style::iconButton(QString::fromUtf8("🔓"), t("Lock aspect ratio"), shapeInner);
        connect(lockBtn_, &QPushButton::clicked, this, [this] {
            lock_ = !lock_;
            canvas_->lock_ = lock_;
            lockBtn_->setText(lock_ ? QString::fromUtf8("🔒") : QString::fromUtf8("🔓"));
        });
        f->addRow("<b>" + t("Size") + "</b>", rowOf(shapeInner, {lab(t("Width"), shapeInner), num("box.w", 0, 0, 1, 'W', shapeInner), lockBtn_, lab(t("Height"), shapeInner), num("box.h", 0, 0, 1, 'H', shapeInner)}));
        f->addRow("<b>" + t("Transform") + "</b>", rowOf(shapeInner, {lab(nm("Rotation °"), shapeInner), num("box.rotation", -360, 360, 1, 0, shapeInner), lab(t("Corner radius"), shapeInner), num("box.radius", 0, 1000, 1, 0, shapeInner)}));
        f->addRow("<b>" + t("Opacity") + "</b>", slider("box.opacity", 0, 1, 0.01, shapeInner));
        f->addRow("<b>" + t("Padding") + "</b>", slider("box.padding", 0, 120, 1, shapeInner));
        sv->addLayout(f);
        QFormLayout *sf = nullptr;
        sv->addWidget(section("box.fill.on", t("Fill"), shapeInner, sf));
        sf->addRow(t("Colour"), rowOf(shapeInner, {color("box.fill.color", shapeInner), lab(t("Opacity"), shapeInner), slider("box.fill.alpha", 0, 1, 0.01, shapeInner)}, false));
        sv->addWidget(section("box.stroke.on", t("Stroke"), shapeInner, sf));
        sf->addRow(t("Colour"), rowOf(shapeInner, {color("box.stroke.color", shapeInner), lab(t("Width"), shapeInner), num("box.stroke.width", 0, 60, 1, 0, shapeInner)}));
        sv->addWidget(section("box.shadow.on", t("Shadow"), shapeInner, sf));
        sf->addRow(t("Colour"), rowOf(shapeInner, {color("box.shadow.color", shapeInner), lab(t("Opacity"), shapeInner), slider("box.shadow.alpha", 0, 1, 0.01, shapeInner)}, false));
        sf->addRow(t("Blur"), rowOf(shapeInner, {num("box.shadow.blur", 0, 300, 1, 0, shapeInner), lab("X", shapeInner), num("box.shadow.x", -300, 300, 1, 0, shapeInner), lab("Y", shapeInner),
                                                 num("box.shadow.y", -300, 300, 1, 0, shapeInner)}));
        sv->addWidget(section("box.feather.on", t("Feathering"), shapeInner, sf));
        sf->addRow(t("Amount"), slider("box.feather.amount", 0, 150, 1, shapeInner));
        sv->addWidget(section("box.blur.on", t("Background blur"), shapeInner, sf));
        sf->addRow(t("Amount"), slider("box.blur.amount", 0, 80, 1, shapeInner));
        sv->addWidget(check("box.visible", t("Visibility (show the text box)"), shapeInner));
        sv->addStretch(1);
    }
    auto *shapeScroll = new QScrollArea;
    shapeScroll->setWidgetResizable(true);
    shapeScroll->setFrameShape(QFrame::NoFrame);
    shapeScroll->setWidget(shapeInner);
    shapeScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    tabs_->addTab(shapeScroll, t("Shape"));

    // ----- Text tab -----
    auto *textInner = new QWidget;
    auto *tv = new QVBoxLayout(textInner);
    tv->setSpacing(6);
    {
        auto *font = new QFontComboBox(textInner);
        font->setObjectName("fontCombo");
        font->setEditable(true);
        font->setMinimumWidth(200);
        // A font the theme names that this computer doesn't have (made on another computer, or a font
        // since removed): say so, since Pillar draws the text in a similar font instead
        auto *missing = new QLabel(textInner);
        missing->setObjectName("fontMissing");
        missing->setWordWrap(true);
        missing->setStyleSheet("color:#e0a040;");
        missing->hide();
        auto showMissing = [missing](const QString &fam) {
            const bool gone = !fam.trimmed().isEmpty() && !Fonts::isAvailable(fam);
            missing->setText(gone ? t("“%1” isn't installed on this computer; Pillar shows a similar font instead.").arg(fam.trimmed()) : QString());
            missing->setVisible(gone);
        };
        binds_.push_back({"text.font", [this, font, showMissing] {
                              QSignalBlocker b(font);
                              const QString fam = pj::toQString(pj::path(T(), "text.font"));
                              font->setCurrentText(fam);
                              showMissing(fam);
                          }});
        // Only the user's own choice changes the theme: picked from the list, or typed. (The combo also
        // changes its text by itself when the font list is rebuilt after fonts are added.)
        auto pick = [this, setVal, showMissing](const QString &s) {
            const QString f = s.trimmed();
            if (f.isEmpty() || f == pj::toQString(pj::path(T(), "text.font"))) return;
            setVal("text.font", ss(f));
            showMissing(f);
        };
        connect(font, &QComboBox::textActivated, this, pick);
        connect(font->lineEdit(), &QLineEdit::editingFinished, this, [font, pick] { pick(font->currentText()); });
        auto *findFonts = Style::button(QString::fromUtf8("↻"), nm("Look for newly installed fonts"), textInner);
        findFonts->setObjectName("fontRescan");
        findFonts->setFixedWidth(34);
        connect(findFonts, &QPushButton::clicked, this, [this, findFonts] {
            findFonts->setEnabled(false);
            QPointer<QPushButton> btn(findFonts);
            QPointer<ThemeEditor> self(this);
            FontLibrary::instance().rescan([self, btn](const QStringList &fams) {
                if (btn) btn->setEnabled(true);
                if (!self) return;
                if (fams.isEmpty())
                    Style::toast(self, t("No new fonts found. Fonts installed on this computer are all in the list."));
                else
                    Style::toast(self, t("Found %1 new fonts: %2").arg(fams.size()).arg(fams.join(", ")));
            });
        });
        auto *addFont = Style::button(QString::fromUtf8("＋"), nm("Add a font file…"), textInner);
        addFont->setObjectName("fontAdd");
        addFont->setFixedWidth(34);
        connect(addFont, &QPushButton::clicked, this, [this, font, pick] {
            const QStringList files = QFileDialog::getOpenFileNames(this, t("Add a font file…"), QString(),
                                                                    nm("Fonts (*.ttf *.otf *.ttc *.otc)"));
            if (files.isEmpty()) return;
            QString err;
            const QStringList fams = FontLibrary::instance().addFiles(files, &err);
            if (!err.isEmpty()) Style::toast(this, t(err));
            if (fams.isEmpty()) return;
            font->setCurrentText(fams.first());
            pick(fams.first());
            Style::toast(this, t("Added font: %1").arg(fams.join(", ")));
        });
        tv->addWidget(rowOf(textInner, {font, findFonts, addFont}, false));
        tv->addWidget(missing);
        // Fonts found while the editor is open (installed meanwhile, or by the buttons above): the combo
        // lists them by itself; the warning and the picture need doing again
        connect(&FontLibrary::instance(), &FontLibrary::fontsAdded, this, [this, font, showMissing] {
            const QString fam = pj::toQString(pj::path(T(), "text.font"));
            {
                QSignalBlocker b(font);
                font->setCurrentText(fam);
            }
            showMissing(fam);
            canvas_->refresh();
        });
        tv->addWidget(rowOf(textInner, {combo("text.weight", {{"100", "Thin"}, {"300", "Light"}, {"400", "Regular"}, {"500", "Medium"}, {"600", "Semibold"},
                                                               {"700", "Bold"}, {"800", "Extra bold"}, {"900", "Black"}},
                                              true, textInner),
                                        num("text.size", 8, 400, 1, 0, textInner)}));
        auto toggle = [this, textInner](const char *label, const char *tip, const std::string &key) {
            auto *b = Style::button(QString::fromUtf8(label), nm(tip), textInner);
            b->setFixedWidth(34);
            connect(b, &QPushButton::clicked, this, [this, key] {
                pj::setPath(T(), key, !pj::truthy(pj::path(T(), key)));
                changed(true);
            });
            toggles_.push_back({b, [this, key] { return pj::truthy(pj::path(T(), key)); }});
            return b;
        };
        auto *bB = toggle("B", "Bold", "text.bold");
        bB->setStyleSheet("font-weight:800;");
        auto *bI = toggle("I", "Italic", "text.italic");
        bI->setStyleSheet("font-style:italic;");
        auto *bU = toggle("U", "Underline", "text.underline");
        bU->setStyleSheet("text-decoration:underline;");
        auto *bS = toggle("S", "Strikethrough", "text.strike");
        bS->setStyleSheet("text-decoration:line-through;");
        tv->addWidget(rowOf(textInner, {bB, bI, bU, bS}));
        auto *content = new QPlainTextEdit(textInner);
        content->setPlaceholderText(nm("Text for this object…"));
        content->setMaximumHeight(80);
        binds_.push_back({"content", [this, content] {
                              if (content->hasFocus()) return;
                              QSignalBlocker b(content);
                              content->setPlainText(pj::toQString(pj::path(T(), "content")));
                          }});
        connect(content, &QPlainTextEdit::textChanged, this, [content, setVal] { setVal("content", ss(content->toPlainText())); });
        tv->addWidget(tag("objtext", content));
        auto *f = new QFormLayout;
        f->addRow(t("Capitalization"), combo("text.caps", {{"none", "None"}, {"upper", "All Caps"}, {"lower", "lowercase"}, {"title", "Title Case"}}, false, textInner));
        auto *fm = combo("text.fillMode",
                         {{"color", "Text Color"}, {"gradient", "Text Gradient"}, {"media", "Media Fill"}, {"cutout", "Text Cut Out"}, {"invertText", "Text Invert"},
                          {"blurText", "Text Blur"}, {"invertBg", "Background Invert"}, {"blurBg", "Background Blur"}, {"fade", "Text Fade (opacity)"}},
                         false, textInner);
        f->addRow(t("Fill"), rowOf(textInner, {fm, tag("fmc", color("text.color", textInner))}));
        tv->addLayout(f);
        tv->addWidget(tag("fmg", rowOf(textInner, {lab(t("From"), textInner), color("text.gradient.from", textInner), lab(t("To"), textInner), color("text.gradient.to", textInner),
                                                    lab(t("Angle"), textInner), num("text.gradient.angle", -360, 360, 15, 0, textInner)})));
        tv->addWidget(tag("fmfx", rowOf(textInner, {lab(t("Blur"), textInner), slider("text.fx.blur", 2, 60, 1, textInner)}, false)));
        tv->addWidget(tag("fmfade", rowOf(textInner, {lab(t("Fade to"), textInner), slider("text.fade.to", 0, 1, 0.01, textInner), lab(t("Direction"), textInner),
                                                       combo("text.fade.angle", {{"180", "Top → bottom"}, {"0", "Bottom → top"}, {"90", "Left → right"}, {"270", "Right → left"}, {"135", "Diagonal ↘"}}, true, textInner)},
                                          false)));
        auto *fxh = new QLabel(t("Changes what's behind the box: inside the letters (text) or around them (background). Works best over a picture or video."), textInner);
        fxh->setProperty("hint", true);
        fxh->setWordWrap(true);
        tv->addWidget(tag("fmfxh", fxh));
        auto *cuth = new QLabel(nm("Letters are cut out of the shape, so whatever is behind it shows through. Set the shape colour under Shape ▸ Fill."), textInner);
        cuth->setProperty("hint", true);
        cuth->setWordWrap(true);
        tv->addWidget(tag("fmx", cuth));
        auto *mediaE = new QLineEdit(textInner);
        mediaE->setReadOnly(true);
        mediaE->setPlaceholderText(nm("Choose an image…"));
        binds_.push_back({"text.media", [this, mediaE] { mediaE->setText(pj::toQString(pj::path(T(), "text.media"))); }});
        auto *mpick = Style::button(nm("Browse…"), QString(), textInner);
        connect(mpick, &QPushButton::clicked, this, [this, setVal] {
            const QString fn = QFileDialog::getOpenFileName(this, t("Image"), QString(), kImageFilter);
            if (!fn.isEmpty()) setVal("text.media", ss(fn));
        });
        tv->addWidget(tag("fmm", rowOf(textInner, {mediaE, mpick}, false)));
        auto *f2 = new QFormLayout;
        f2->addRow(t("Scaling"), combo("text.scaling", {{"fit", "Scale down to fit"}, {"none", "None (fixed size)"}}, false, textInner));
        auto setBtn = [this, textInner](const char *glyph, const char *tip, const std::string &key, const QString &val) {
            auto *b = Style::button(QString::fromUtf8(glyph), nm(tip), textInner);
            b->setFixedWidth(38);
            connect(b, &QPushButton::clicked, this, [this, key, val] {
                pj::setPath(T(), key, ss(val));
                changed(true);
            });
            toggles_.push_back({b, [this, key, val] { return pj::toQString(pj::path(T(), key)) == val; }});
            return b;
        };
        f2->addRow(t("Align"), rowOf(textInner, {setBtn("⯇≡", "Left", "text.align", "left"), setBtn("≡", "Centre", "text.align", "center"), setBtn("≡⯈", "Right", "text.align", "right"),
                                                 setBtn("☰", "Justify", "text.align", "justify"), setBtn("⤒", "Top", "text.valign", "top"), setBtn("↕", "Middle", "text.valign", "middle"),
                                                 setBtn("⤓", "Bottom", "text.valign", "bottom")}));
        f2->addRow(t("Line spacing"), slider("text.lineHeight", 0.8, 2, 0.02, textInner));
        f2->addRow(t("Letter"), slider("text.letterSpacing", -5, 30, 0.5, textInner));
        tv->addLayout(f2);
        QFormLayout *sf = nullptr;
        tv->addWidget(section("text.stroke.on", t("Stroke"), textInner, sf));
        sf->addRow(t("Colour"), rowOf(textInner, {color("text.stroke.color", textInner), lab(t("Width"), textInner), num("text.stroke.width", 0, 30, 0.5, 0, textInner)}));
        tv->addWidget(section("text.shadow.on", t("Shadow"), textInner, sf));
        sf->addRow(t("Colour"), rowOf(textInner, {color("text.shadow.color", textInner), lab(t("Opacity"), textInner), slider("text.shadow.alpha", 0, 1, 0.01, textInner)}, false));
        sf->addRow(t("Blur"), rowOf(textInner, {num("text.shadow.blur", 0, 300, 1, 0, textInner), lab("X", textInner), num("text.shadow.x", -300, 300, 1, 0, textInner), lab("Y", textInner),
                                                num("text.shadow.y", -300, 300, 1, 0, textInner)}));
        tv->addWidget(tag("mainonly", section("ref.show", t("Scripture reference"), textInner, sf)));
        sf->addRow(t("Position"), combo("ref.position", {{"bottom", "Bottom of screen"}, {"top", "Top of screen"}, {"below", "Under the text, in the box"}}, false, textInner));
        sf->addRow(t("Size"), num("ref.size", 10, 120, 1, 0, textInner));
        tv->addStretch(1);
    }
    auto *textScroll = new QScrollArea;
    textScroll->setWidgetResizable(true);
    textScroll->setFrameShape(QFrame::NoFrame);
    textScroll->setWidget(textInner);
    textScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    textTab_ = textScroll;
    tabs_->addTab(textScroll, t("Text"));

    // ----- wiring -----
    connect(scopeBox_, &QComboBox::activated, this, [this] {
        commitTimer_.stop();
        commit();
        scope_ = scopeBox_->currentData().toString();
        sel_ = "main";
        theme_ = loadScope(scope_);
        changed(true);
    });
    connect(preset_, &QComboBox::activated, this, [this] {
        const QString k = preset_->currentData().toString();
        preset_->setCurrentIndex(0);
        for (const auto &[id, p] : Themes::presets())
            if (qs(id) == k) {
                Json parts = p;
                parts.erase("label");
                sel_ = "main";
                theme_ = Themes::normTheme(pj::merge(theme_, parts));
                changed(true);
            }
    });
    connect(copy, &QPushButton::clicked, this, [this] {
        clip_ = theme_;
        Style::toast(this, t("Style copied"));
    });
    connect(paste, &QPushButton::clicked, this, [this] {
        if (!clip_.is_object()) { Style::toast(this, t("Copy a style first.")); return; }
        sel_ = "main";
        theme_ = Themes::normTheme(clip_);
        changed(true);
        Style::toast(this, t("Style pasted"));
    });
    connect(reset, &QPushButton::clicked, this, [this] {
        if (scope_ == "default") {
            if (!w_->ask(QString::fromUtf8("Reset the default theme to Pillar’s original style?"))) return;
            sel_ = "main";
            theme_ = Themes::normTheme(Json::object());
            changed(true);
        } else {
            commitTimer_.stop();
            if (Json *tg = w_->scopeTarget(scope_)) { tg->erase("theme"); tg->erase("textStyle"); }
            w_->refreshAfterTheme();
            theme_ = loadScope(scope_);
            changed(true);
            Style::toast(this, t("Now using the default theme"));
        }
    });
    connect(doneB, &QPushButton::clicked, this, &QDialog::accept);
    connect(addT, &QPushButton::clicked, this, [this] { addObject("text"); });
    connect(addS, &QPushButton::clicked, this, [this] { addObject("shape"); });
    connect(addI, &QPushButton::clicked, this, [this] {
        const QString f = QFileDialog::getOpenFileName(this, t("Image"), QString(), kImageFilter);
        if (!f.isEmpty()) addObject("image", f);
    });
    connect(objList_, &QListWidget::currentRowChanged, this, [this](int) {
        if (filling_ || !objList_->currentItem()) return;
        const QString id = objList_->currentItem()->data(Qt::UserRole).toString();
        if (id != sel_) select(id);
    });
    connect(objList_, &QListWidget::itemChanged, this, [this](QListWidgetItem *it) {
        if (filling_) return;
        const QString id = it->data(Qt::UserRole).toString();
        Json *target = nullptr;
        if (id == "main") target = &theme_;
        else
            for (auto &o : layers()) if (pj::str(o, "id") == id) target = &o;
        if (!target) return;
        const bool vis = it->checkState() == Qt::Checked;
        bool dirty = false;
        if ((pj::at(pj::at(*target, "box"), "visible") != Json(false)) != vis) { (*target)["box"]["visible"] = vis; dirty = true; }
        if (id != "main") {
            const QString name = it->text().trimmed();
            if (!name.isEmpty() && name != pj::str(*target, "name") && it->text() != pj::str(*target, "_shown")) { (*target)["name"] = ss(name); dirty = true; }
        }
        if (dirty) changed(true);
    });
    auto move = [this](int d) {
        Json &L = layers();
        int i = -1;
        for (int k = 0; k < int(L.size()); ++k) if (pj::str(L[k], "id") == sel_) i = k;
        const int j = i + d;
        if (i < 0 || j < 0 || j >= int(L.size())) return;
        std::swap(L[i], L[j]);
        changed(true);
    };
    connect(up, &QPushButton::clicked, this, [move] { move(1); });
    connect(down, &QPushButton::clicked, this, [move] { move(-1); });
    connect(objDup_, &QPushButton::clicked, this, [this] {
        Json *o = selObject();
        if (!o) return;
        Json c = *o;
        const std::string id = "o" + ss(QString::number(QDateTime::currentMSecsSinceEpoch(), 36));
        c["id"] = id;
        c["box"]["x"] = pj::num(c["box"], "x") + 2;
        c["box"]["y"] = pj::num(c["box"], "y") + 2;
        c["name"] = "";
        Json &L = layers();
        for (size_t k = 0; k < L.size(); ++k)
            if (pj::str(L[k], "id") == sel_) { L.insert(L.begin() + k + 1, c); break; }
        sel_ = qs(id);
        changed(true);
    });
    connect(objDel_, &QPushButton::clicked, this, [this] {
        if (!selObject()) return;
        Json &L = layers();
        for (size_t k = 0; k < L.size(); ++k)
            if (pj::str(L[k], "id") == sel_) { L.erase(L.begin() + k); break; }
        sel_ = "main";
        changed(true);
    });
    connect(thisSlide_, &QCheckBox::toggled, this, [this](bool on) {
        if (filling_) return;
        Json *o = selObject();
        if (!o) return;
        (*o)["slides"] = on ? Json::array({sampleIdx_}) : Json();
        changed(true);
    });

    theme_ = loadScope(scope_);
    if (textTab) tabs_->setCurrentIndex(1);
    changed(true);
}

Json ThemeEditor::loadScope(const QString &scope) {
    // one slide: its own look if it has one, otherwise the one it shows now (with its text changes)
    if (scope.startsWith("slide:")) {
        Json *tg = w_->scopeTarget(scope);
        Json *it = w_->curItem();
        Json th = Themes::normTheme(tg && pj::at(*tg, "theme").is_object() ? pj::at(*tg, "theme")
                                    : it ? w_->themeForSlide(*it, scope.mid(6).toInt()) : pj::at(w_->S(), "theme"));
        if (tg && pj::at(*tg, "theme").is_object() && pj::at(*tg, "textStyle").is_object())
            th["text"] = pj::merge(pj::at(th, "text"), pj::at(*tg, "textStyle"));
        Json objs = Json::array();
        for (const auto &o : pj::at(th, "objects")) objs.push_back(pj::str(o, "id") == "main" ? Json{{"id", "main"}} : Themes::normObject(o));
        th["objects"] = objs;
        return th;
    }
    Json src = pj::at(w_->S(), "theme");
    if (scope != "default")
        if (Json *tg = w_->scopeTarget(scope); tg && pj::at(*tg, "theme").is_object()) src = pj::at(*tg, "theme");
    Json th = Themes::normTheme(src);
    // Advanced Edit's text changes for the whole song/presentation/item: shown here, and made part of
    // its style when saved (so what you change here isn't hidden under them)
    if (scope != "default")
        if (Json *tg = w_->scopeTarget(scope); tg && pj::at(*tg, "textStyle").is_object())
            th["text"] = pj::merge(pj::at(th, "text"), pj::at(*tg, "textStyle"));
    Json objs = Json::array();
    for (const auto &o : pj::at(th, "objects")) objs.push_back(pj::str(o, "id") == "main" ? Json{{"id", "main"}} : Themes::normObject(o));
    th["objects"] = objs;
    return th;
}

Json &ThemeEditor::layers() {
    Json &L = theme_["objects"];
    if (!L.is_array()) L = Json::array();
    bool has = false;
    for (const auto &o : L) if (pj::str(o, "id") == "main") has = true;
    if (!has) L.push_back({{"id", "main"}});
    return L;
}

Json *ThemeEditor::selObject() {
    if (sel_ == "main") return nullptr;
    for (auto &o : layers()) if (pj::str(o, "id") == sel_) return &o;
    return nullptr;
}

Json &ThemeEditor::T() {
    Json *o = selObject();
    return o ? *o : theme_;
}

QSize ThemeEditor::dims() const { return SlideRenderer::resolve(w_->previewSettings()); }

void ThemeEditor::select(const QString &id) {
    sel_ = id;
    if (!selObject()) sel_ = "main";
    refresh();
    renderObjects();
    canvas_->update();
}

QImage ThemeEditor::renderCanvas(QSize size) {
    Json s = w_->previewSettings();
    s["transition"] = 0;
    s["theme"] = theme_;
    Json p = sample_;
    p["theme"] = theme_;
    const Json &m = w_->liveMedia();
    const bool media = m.is_object() && !pj::boolean(m, "logo");
    return SlideRenderer::renderImage(size, p, s, w_->engine()->backgroundFrame(), media ? w_->engine()->frame() : QImage(), media ? m : Json());
}

void ThemeEditor::changed(bool fillInputs) {
    if (fillInputs) {
        refresh();
        renderObjects();
    } else {
        for (auto &[b, on] : toggles_) {
            b->setProperty("on", on());
            b->style()->unpolish(b);
            b->style()->polish(b);
        }
    }
    canvas_->refresh();
    commitTimer_.start();
}

void ThemeEditor::commit() {
    Json th = theme_;
    if (scope_ == "default") {
        w_->S()["theme"] = th;
        w_->pushSettings();
        w_->saveSoon();
    } else {
        Json *tg = w_->scopeTarget(scope_);
        if (!tg) return;
        (*tg)["theme"] = th;
        tg->erase("textStyle");   // now part of the theme (see loadScope)
        w_->refreshAfterTheme();
    }
}

void ThemeEditor::done(int r) {
    if (commitTimer_.isActive()) {
        commitTimer_.stop();
        commit();
    }
    QDialog::done(r);
}

void ThemeEditor::paintPanels() {
    Json *o = selObject();
    const QString type = o ? pj::str(*o, "type") : "main";
    const QString fm = pj::toQString(pj::path(T(), "text.fillMode"), "color");
    for (auto &[tg, w] : tagged_) {
        bool show = true;
        if (tg == "objimg") show = type == "image";
        else if (tg == "objtext") show = type == "text";
        else if (tg == "mainonly") show = type == "main";
        else if (tg == "fmc") show = fm == "color" || fm == "fade";
        else if (tg == "fmg") show = fm == "gradient";
        else if (tg == "fmm") show = fm == "media";
        else if (tg == "fmx") show = fm == "cutout";
        else if (tg == "fmfx") show = fm == "blurText" || fm == "blurBg";
        else if (tg == "fmfxh") show = fm == "invertText" || fm == "blurText" || fm == "invertBg" || fm == "blurBg";
        else if (tg == "fmfade") show = fm == "fade";
        w->setVisible(show);
    }
    const bool textOk = type != "shape" && type != "image";
    tabs_->setTabVisible(1, textOk);
    if (!textOk && tabs_->currentIndex() == 1) tabs_->setCurrentIndex(0);
    if (type == "image") objMedia_->setText(pj::str(*o, "media"));
}

void ThemeEditor::refresh() {
    filling_ = true;
    for (auto &b : binds_) b.load();
    for (auto &[b, on] : toggles_) {
        b->setProperty("on", on());
        b->style()->unpolish(b);
        b->style()->polish(b);
    }
    paintPanels();
    filling_ = false;
}

void ThemeEditor::renderObjects() {
    filling_ = true;
    objList_->clear();
    const Json &L = layers();
    for (int i = int(L.size()) - 1; i >= 0; --i) {
        const Json &o = L[i];
        const QString id = pj::str(o, "id");
        QString icon, name;
        bool vis;
        if (id == "main") {
            icon = QString::fromUtf8("¶");
            name = t("Slide text");
            vis = pj::at(pj::at(theme_, "box"), "visible") != Json(false);
        } else {
            const QString type = pj::str(o, "type");
            icon = type == "text" ? "T" : type == "image" ? QString::fromUtf8("🖼") : QString::fromUtf8("▭");
            name = pj::str(o, "name");
            if (name.isEmpty()) {
                if (type == "text") name = pj::str(o, "content").section('\n', 0, 0).trimmed();
                else if (type == "image") name = baseName(pj::str(o, "media"));
                if (name.isEmpty()) name = t(type == "text" ? "Text" : type == "image" ? "Image" : "Shape");
            }
            vis = pj::at(pj::at(o, "box"), "visible") != Json(false);
        }
        auto *it = new QListWidgetItem(icon + "  " + name);
        it->setData(Qt::UserRole, id);
        it->setFlags(Qt::ItemIsEnabled | Qt::ItemIsSelectable | Qt::ItemIsUserCheckable | (id == "main" ? Qt::NoItemFlags : Qt::ItemIsEditable));
        it->setCheckState(vis ? Qt::Checked : Qt::Unchecked);
        it->setToolTip(t("Tick to show, untick to hide. Double-click to rename."));
        if (!vis) it->setForeground(QColor("#6b717a"));
        objList_->addItem(it);
        if (id == sel_) objList_->setCurrentItem(it);
    }
    Json *o = selObject();
    objDel_->setEnabled(o);
    objDup_->setEnabled(o);
    thisSlide_->setVisible(o && sampleIdx_ >= 0);
    if (o) {
        const Json &sl = pj::at(*o, "slides");
        thisSlide_->setChecked(sl.is_array() && !sl.empty());
        const int n = sl.is_array() && !sl.empty() ? int(pj::toNumber(sl[0])) : sampleIdx_;
        thisSlide_->setText(t("Only on this slide") + QString(" (%1)").arg(n + 1));
    }
    filling_ = false;
}

void ThemeEditor::addObject(const QString &type, const QString &media) {
    Json &L = layers();
    const std::string id = "o" + ss(QString::number(QDateTime::currentMSecsSinceEpoch(), 36));
    Json box = type == "shape" ? Json{{"x", 10}, {"y", 70}, {"w", 80}, {"h", 20}, {"fill", {{"on", true}, {"color", "#011f53"}, {"alpha", 0.85}}}, {"radius", 12}}
             : type == "image" ? Json{{"x", 75}, {"y", 5}, {"w", 20}, {"h", 20}}
                               : Json{{"x", 20}, {"y", 5}, {"w", 60}, {"h", 18}};
    Json o = Themes::normObject({{"id", id}, {"type", ss(type)}, {"media", ss(media)}, {"content", type == "text" ? ss(t("New text")) : ""}, {"box", box}});
    // shapes go just behind the slide text (e.g. a bar under the lyrics); text and pictures go on top
    if (type == "shape") {
        size_t k = 0;
        for (; k < L.size(); ++k) if (pj::str(L[k], "id") == "main") break;
        L.insert(L.begin() + k, o);
    } else L.push_back(o);
    sel_ = qs(id);
    changed(true);
}

void ThemeEditor::keyPressEvent(QKeyEvent *e) {
    QWidget *f = focusWidget();
    const bool typing = f && (f->inherits("QLineEdit") || f->inherits("QPlainTextEdit") || f->inherits("QAbstractSpinBox") || f->inherits("QComboBox"));
    if (!typing) {
        if (e->key() == Qt::Key_Delete && selObject()) { objDel_->click(); return; }
        const bool big = e->modifiers() & Qt::ShiftModifier;
        const double s = big ? 1 : 0.1;
        Json &b = T()["box"];
        bool moved = true;
        switch (e->key()) {
        case Qt::Key_Left: b["x"] = pj::num(b, "x") - s; break;
        case Qt::Key_Right: b["x"] = pj::num(b, "x") + s; break;
        case Qt::Key_Up: b["y"] = pj::num(b, "y") - s; break;
        case Qt::Key_Down: b["y"] = pj::num(b, "y") + s; break;
        default: moved = false;
        }
        if (moved) { changed(true); return; }
    }
    if (e->key() == Qt::Key_Escape) { accept(); return; }
    QDialog::keyPressEvent(e);
}

// =====================================================================================
// ControlWindow entry point
// =====================================================================================
void ControlWindow::openThemeEditor(const QString &pref, const QString &label, const Json &sample, bool textTab, int sampleIdx) {
    std::vector<ThemeEditor::Scope> scopes = {{"default", t(QString::fromUtf8("Default theme — all slides"))}};
    QString itemScope;
    bool itemHasTheme = false;
    if (cur_.on) {
        Json *it = curItem();
        const QString type = it ? pj::str(*it, "type") : QString();
        if (type == "song") {
            if (Json *s = findSong(pj::str(*it, "songId"))) {
                itemScope = "song:" + pj::str(*s, "id");
                scopes.push_back({itemScope, t(QString::fromUtf8("This song only — ")) + pj::str(*s, "title")});
                itemHasTheme = pj::at(*s, "theme").is_object();
            }
        } else if (type == "pres") {
            if (Json *p = findPres(pj::str(*it, "presId"))) {
                itemScope = "pres:" + pj::str(*p, "id");
                scopes.push_back({itemScope, t(QString::fromUtf8("This presentation only — ")) + pj::str(*p, "title")});
                itemHasTheme = pj::at(*p, "theme").is_object();
            }
        } else if (it && !cur_.itemId.isEmpty() && type != "media") {
            itemScope = "item:" + pj::str(*it, "id");
            scopes.push_back({itemScope, t(QString::fromUtf8("This playlist item only — ")) + itemTitle(*it)});
            itemHasTheme = pj::at(*it, "theme").is_object();
        }
    }
    // "slide": this slide only (from Advanced Edit), with the wider choices still in the list
    if (pref == "slide" && sampleIdx >= 0 && !itemScope.isEmpty())
        scopes.push_back({QString("slide:%1").arg(sampleIdx), t(QString("This slide only — slide %1").arg(sampleIdx + 1))});
    QString scope = "default";
    if (pref == "slide" && sampleIdx >= 0 && !itemScope.isEmpty()) scope = QString("slide:%1").arg(sampleIdx);
    else if (pref == "slide") scope = itemScope.isEmpty() ? QString("default") : itemScope;
    else if (pref.contains(':')) {
        scopes = {{pref, label.isEmpty() ? pref : label}};
        scope = pref;
    } else if (pref != "default" && !itemScope.isEmpty() && (itemHasTheme || pref == "item")) scope = itemScope;

    // Sample: the slide that's open (or live), otherwise a short lyric
    Json smp;
    int idx = -1;
    if (sample.is_object()) {
        smp = sample;
        idx = sampleIdx;
    }
    else {
        const int sIdx = cur_.on && !liveKey_.isEmpty() && liveKey_ == cur_.key ? std::max(0, liveIdx_) : 0;
        if (sIdx < int(slides_.size()) && !slides_[sIdx].text.isEmpty()) {
            smp = slides_[sIdx].renderPayload(sIdx);
            idx = sIdx;
        } else smp = {{"text", "Amazing grace! How sweet the sound\nThat saved a wretch like me!"}};
        if (pj::str(smp, "reference").isEmpty()) smp["reference"] = ss(QString::fromUtf8("John 3:16  ·  KJV"));
    }
    smp.erase("theme");
    ThemeEditor ed(this, scopes, scope, smp, idx, textTab);
    ed.exec();
    if (themeBrowser_ && themeBrowser_->isVisible()) themeBrowser_->render();
}
