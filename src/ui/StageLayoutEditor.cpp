// Stage Layouts: design what the band and speaker see. Objects (current/next text, slide pictures,
// notes, clock, timer, message, title, free text) are placed in % of the screen.
#include "ControlWindow.h"

#include "Style.h"
#include "core/I18n.h"
#include "output/StageView.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QDoubleSpinBox>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMenu>
#include <QMouseEvent>
#include <QPainter>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QSlider>
#include <QSpinBox>
#include <QSplitter>
#include <QVBoxLayout>

using I18n::t;

namespace {

const std::vector<std::pair<QString, const char *>> &slTypes() {
    static const std::vector<std::pair<QString, const char *>> v = {
        {"current", "Current Slide Text"}, {"next", "Next Slide Text"}, {"curslide", "Current Slide (picture)"}, {"nextslide", "Next Slide (picture)"},
        {"notes", "Slide Notes"},          {"clock", "Clock"},          {"timer", "Stage Timer"},              {"message", "Stage Message"},
        {"title", "Slide Title"},          {"text", "Text"}};
    return v;
}
QString typeName(const QString &k) {
    for (const auto &[a, b] : slTypes()) if (a == k) return t(b);
    return k;
}

Json slObject(const QString &type, const Json &box) {
    const bool clockOrTimer = type == "clock" || type == "timer";
    Json o = {{"id", uid()},
              {"type", ss(type)},
              {"x", 5}, {"y", 5}, {"w", 40}, {"h", 20},
              {"size", type == "current" ? 150 : 90},
              {"color", type == "next" ? "#fdc906" : type == "timer" ? "#ff8a1e" : type == "message" ? "#011f53" : "#ffffff"},
              {"align", clockOrTimer ? "center" : "left"},
              {"valign", "middle"},
              {"bold", true},
              {"label", type != "text" && type != "message"},
              {"labelText", ""},
              {"labelColor", "#fdc906"},
              {"bgOn", type == "message"},
              {"bg", type == "message" ? "#fdc906" : "#000000"},
              {"bgAlpha", 1},
              {"border", clockOrTimer},
              {"borderColor", "#fdc906"},
              {"borderWidth", 3},
              {"text", type == "text" ? ss(t("Your text")) : ""}};
    for (auto it = box.begin(); it != box.end(); ++it) o[it.key()] = it.value();
    return o;
}

Json slTemplate(const QString &name) {
    return {{"id", uid()},
            {"name", ss(name)},
            {"bg", "#000000"},
            {"objects", Json::array({slObject("current", {{"x", 2}, {"y", 2}, {"w", 96}, {"h", 47}, {"size", 170}}),
                                     slObject("next", {{"x", 2}, {"y", 51}, {"w", 96}, {"h", 29}, {"size", 120}}),
                                     slObject("timer", {{"x", 3}, {"y", 83}, {"w", 29}, {"h", 15}, {"size", 110}}),
                                     slObject("clock", {{"x", 35.5}, {"y", 83}, {"w", 29}, {"h", 15}, {"size", 110}}),
                                     slObject("message", {{"x", 68}, {"y", 83}, {"w", 29}, {"h", 15}, {"size", 64}})})}};
}

// The canvas: a sample stage display with the selected object's frame on top
class SlCanvas : public QWidget {
public:
    std::function<Json *()> layout;
    std::function<QString()> selected;
    std::function<void(const QString &)> select;
    std::function<void()> changed, committed;
    StageView *view;

    SlCanvas(MediaEngine *engine, QWidget *parent) : QWidget(parent) {
        view = new StageView(engine, this);
        view->setSample(true);
        view->setAttribute(Qt::WA_TransparentForMouseEvents);
        overlay_ = new Overlay(this);
        setMinimumSize(480, 270);
    }
    QRectF area() const {
        QSizeF s(16, 9);
        s.scale(QSizeF(width() - 10, height() - 10), Qt::KeepAspectRatio);
        return QRectF((width() - s.width()) / 2, (height() - s.height()) / 2, s.width(), s.height());
    }
    void refresh() {
        view->setGeometry(area().toRect());
        overlay_->setGeometry(rect());
        overlay_->raise();
        overlay_->update();
        view->update();
    }

protected:
    void resizeEvent(QResizeEvent *) override { refresh(); }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#101317"));
    }

private:
    class Overlay : public QWidget {
    public:
        explicit Overlay(SlCanvas *c) : QWidget(c), c_(c) { setMouseTracking(true); }

    protected:
        QRectF objRect(const Json &o) const {
            const QRectF a = c_->area();
            return QRectF(a.x() + pj::num(o, "x") / 100 * a.width(), a.y() + pj::num(o, "y") / 100 * a.height(), pj::num(o, "w") / 100 * a.width(),
                          pj::num(o, "h") / 100 * a.height());
        }
        const Json *sel() const {
            Json *L = c_->layout();
            if (!L) return nullptr;
            for (const auto &o : pj::at(*L, "objects")) if (pj::str(o, "id") == c_->selected()) return &o;
            return nullptr;
        }
        void paintEvent(QPaintEvent *) override {
            QPainter p(this);
            Json *L = c_->layout();
            if (!L) return;
            p.setPen(QPen(QColor(255, 255, 255, 50), 1, Qt::DotLine));
            for (const auto &o : pj::at(*L, "objects")) p.drawRect(objRect(o));
            if (const Json *o = sel()) {
                const QRectF r = objRect(*o);
                p.setPen(QPen(QColor("#fdc906"), 2));
                p.drawRect(r);
                p.setBrush(QColor("#fdc906"));
                for (QPointF c : {r.topLeft(), r.topRight(), r.bottomLeft(), r.bottomRight()}) p.drawRect(QRectF(c.x() - 5, c.y() - 5, 10, 10));
            }
        }
        void mousePressEvent(QMouseEvent *e) override {
            Json *L = c_->layout();
            if (!L || e->button() != Qt::LeftButton) return;
            QString h, id;
            if (const Json *o = sel()) {
                const QRectF r = objRect(*o);
                const std::pair<const char *, QPointF> hs[] = {{"nw", r.topLeft()}, {"ne", r.topRight()}, {"sw", r.bottomLeft()}, {"se", r.bottomRight()}};
                for (const auto &[n, c] : hs)
                    if (std::abs(e->position().x() - c.x()) <= 7 && std::abs(e->position().y() - c.y()) <= 7) { h = n; id = pj::str(*o, "id"); }
            }
            if (h.isEmpty()) {
                const Json &objs = pj::at(*L, "objects");
                for (int i = int(objs.size()) - 1; i >= 0; --i)
                    if (objRect(objs[i]).contains(e->position())) { h = "move"; id = pj::str(objs[i], "id"); break; }
            }
            if (h.isEmpty()) return;
            c_->select(id);
            for (const auto &o : pj::at(*L, "objects")) if (pj::str(o, "id") == id) start_ = o;
            drag_ = h;
            from_ = e->position();
        }
        void mouseMoveEvent(QMouseEvent *e) override {
            if (drag_.isEmpty()) return;
            Json *L = c_->layout();
            if (!L) return;
            Json *o = nullptr;
            for (auto &x : (*L)["objects"]) if (pj::str(x, "id") == c_->selected()) o = &x;
            if (!o) return;
            const QRectF a = c_->area();
            const double dx = (e->position().x() - from_.x()) / a.width() * 100, dy = (e->position().y() - from_.y()) / a.height() * 100;
            const bool free = e->modifiers() & Qt::ShiftModifier;
            auto snap = [free](double v) { return free ? v : std::round(v * 2) / 2; };
            const double sx = pj::num(start_, "x"), sy = pj::num(start_, "y"), sw = pj::num(start_, "w"), sh = pj::num(start_, "h");
            Json &O = *o;
            if (drag_ == "move") {
                O["x"] = snap(std::clamp(sx + dx, 0.0, 100 - sw));
                O["y"] = snap(std::clamp(sy + dy, 0.0, 100 - sh));
            }
            if (drag_.contains('e')) O["w"] = snap(std::max(3.0, sw + dx));
            if (drag_.contains('s')) O["h"] = snap(std::max(3.0, sh + dy));
            if (drag_.contains('w')) { O["w"] = snap(std::max(3.0, sw - dx)); O["x"] = sx + sw - pj::num(O, "w"); }
            if (drag_.contains('n')) { O["h"] = snap(std::max(3.0, sh - dy)); O["y"] = sy + sh - pj::num(O, "h"); }
            c_->changed();
        }
        void mouseReleaseEvent(QMouseEvent *) override {
            if (!drag_.isEmpty()) c_->committed();
            drag_.clear();
        }

    private:
        SlCanvas *c_;
        QString drag_;
        Json start_;
        QPointF from_;
    };
    Overlay *overlay_;
};

}  // namespace

void ControlWindow::openStageLayouts() {
    Json &all = pj::arr(S(), "stageLayouts");
    if (all.empty()) all.push_back(slTemplate(t("Current + Next (custom)")));
    static QString layId, objId;
    auto cur = [this]() -> Json * { return pj::findById(pj::arr(S(), "stageLayouts"), ss(layId)); };
    if (!cur()) layId = pj::str(pj::arr(S(), "stageLayouts")[0], "id");
    auto obj = [&]() -> Json * {
        Json *L = cur();
        return L ? pj::findById((*L)["objects"], ss(objId)) : nullptr;
    };
    if (!obj()) {
        const Json &o = pj::at(*cur(), "objects");
        objId = o.empty() ? QString() : pj::str(o[0], "id");
    }

    QDialog d(this);
    d.setWindowTitle(t("Stage Layouts"));
    Style::fitToScreen(&d, 1240, 720);
    auto *v = new QVBoxLayout(&d);
    auto *head = new QHBoxLayout;
    auto *h2 = new QLabel(t("Stage Layouts"), &d);
    h2->setStyleSheet("font-size:14pt; font-weight:700;");
    auto *hh = new QLabel(t("Design what the band and speaker see. Drag objects to move them, drag a corner to resize."), &d);
    hh->setProperty("hint", true);
    auto *useAll = Style::button(t("Use on all stage screens"), t("Show this layout on every stage screen"), &d);
    auto *done = Style::button(t("Done"), QString(), &d, true);
    head->addWidget(h2);
    head->addWidget(hh, 1);
    head->addWidget(useAll);
    head->addWidget(done);
    v->addLayout(head);
    auto *split = new QSplitter(Qt::Horizontal, &d);
    v->addWidget(split, 1);

    // left: layouts and objects
    auto *left = new QWidget(split);
    auto *lv = new QVBoxLayout(left);
    lv->setContentsMargins(0, 0, 6, 0);
    auto subHead = [&](const QString &title, QPushButton *&add, const QString &tip) {
        auto *r = new QHBoxLayout;
        auto *l = new QLabel(title.toUpper(), left);
        l->setProperty("sublabel", true);
        add = Style::iconButton(QString::fromUtf8("＋"), tip, left);
        r->addWidget(l);
        r->addStretch(1);
        r->addWidget(add);
        lv->addLayout(r);
    };
    QPushButton *slNew, *slAdd;
    subHead(t("Layouts"), slNew, t("New layout"));
    auto *layList = new QListWidget(left);
    lv->addWidget(layList, 1);
    auto *lt = new QHBoxLayout;
    auto *slDup = Style::iconButton(QString::fromUtf8("⧉"), t("Duplicate layout"), left);
    auto *slDel = Style::iconButton(QString::fromUtf8("🗑"), t("Delete layout"), left);
    lt->addWidget(slDup);
    lt->addWidget(slDel);
    lt->addStretch(1);
    lv->addLayout(lt);
    subHead(t("Objects"), slAdd, t("Add an object"));
    auto *objList = new QListWidget(left);
    lv->addWidget(objList, 2);
    auto *ot = new QHBoxLayout;
    auto *up = Style::iconButton(QString::fromUtf8("▲"), t("Bring forward"), left);
    auto *down = Style::iconButton(QString::fromUtf8("▼"), t("Send backward"), left);
    auto *oDup = Style::iconButton(QString::fromUtf8("⧉"), t("Duplicate"), left);
    auto *oDel = Style::iconButton(QString::fromUtf8("🗑"), t("Delete object"), left);
    for (auto *b : {up, down, oDup, oDel}) ot->addWidget(b);
    ot->addStretch(1);
    lv->addLayout(ot);
    left->setMinimumWidth(220);
    split->addWidget(left);

    // canvas
    auto *canvas = new SlCanvas(engine_, split);
    split->addWidget(canvas);

    // inspector
    auto *right = new QWidget(split);
    right->setMinimumWidth(330);
    auto *rv = new QVBoxLayout(right);
    auto *ll = new QLabel(t("Layout").toUpper(), right);
    ll->setProperty("sublabel", true);
    rv->addWidget(ll);
    auto *lf = new QFormLayout;
    auto *lname = new QLineEdit(right);
    auto *lbg = new QPushButton(right);
    lbg->setFixedSize(48, 22);
    lf->addRow(t("Name"), lname);
    lf->addRow(t("Background"), lbg);
    rv->addLayout(lf);
    auto *props = new QWidget(right);
    auto *pv = new QVBoxLayout(props);
    pv->setContentsMargins(0, 0, 0, 0);
    auto *ol = new QLabel(t("Object").toUpper(), props);
    ol->setProperty("sublabel", true);
    pv->addWidget(ol);
    auto *pf = new QFormLayout;
    pv->addLayout(pf);
    rv->addWidget(props);
    rv->addStretch(1);
    split->addWidget(right);
    split->setStretchFactor(1, 1);
    split->setSizes({240, 700, 340});

    bool filling = false;
    std::vector<std::function<void()>> loaders;
    QTimer commitT;
    commitT.setSingleShot(true);
    commitT.setInterval(120);
    connect(&commitT, &QTimer::timeout, &d, [this] {
        pushSettings();
        sendStage();
        renderStageScreens();
    });
    std::function<void()> render;
    auto setO = [&](const char *k, const Json &val) {
        if (filling) return;
        Json *o = obj();
        if (!o) return;
        (*o)[k] = val;
        commitT.start();
        render();
    };
    auto colorBtn = [&](QWidget *parent, const char *k) {
        auto *b = new QPushButton(parent);
        b->setFixedSize(40, 22);
        connect(b, &QPushButton::clicked, &d, [&, k] {
            Json *o = obj();
            if (!o) return;
            QColor c = QColorDialog::getColor(QColor(pj::str(*o, k, "#ffffff")), &d);
            if (c.isValid()) setO(k, ss(c.name()));
        });
        loaders.push_back([&, b, k] { if (Json *o = obj()) b->setStyleSheet("background:" + pj::str(*o, k, "#ffffff") + "; border:1px solid #555;"); });
        return b;
    };
    auto numBox = [&](QWidget *parent, const char *k, double mn, double mx, double step) {
        auto *s = new QDoubleSpinBox(parent);
        s->setRange(mn, mx);
        s->setSingleStep(step);
        s->setDecimals(step < 1 ? 1 : 0);
        s->setKeyboardTracking(false);
        connect(s, &QDoubleSpinBox::valueChanged, &d, [&, k](double x) { setO(k, x); });
        loaders.push_back([&, s, k] { if (Json *o = obj()) { QSignalBlocker b(s); s->setValue(pj::num(*o, k)); } });
        return s;
    };
    auto checkBox = [&](QWidget *parent, const char *k, const QString &label) {
        auto *c = new QCheckBox(label, parent);
        connect(c, &QCheckBox::toggled, &d, [&, k](bool on) { setO(k, on); });
        loaders.push_back([&, c, k] { if (Json *o = obj()) { QSignalBlocker b(c); c->setChecked(pj::truthy(pj::at(*o, k))); } });
        return c;
    };
    auto comboBox = [&](QWidget *parent, const char *k, const std::vector<std::pair<QString, QString>> &opts) {
        auto *c = new QComboBox(parent);
        for (const auto &[a, b] : opts) c->addItem(b, a);
        connect(c, &QComboBox::activated, &d, [&, c, k] { setO(k, ss(c->currentData().toString())); });
        loaders.push_back([&, c, k] { if (Json *o = obj()) { QSignalBlocker b(c); c->setCurrentIndex(std::max(0, c->findData(pj::str(*o, k)))); } });
        return c;
    };
    auto row = [&](QWidget *parent, std::initializer_list<QWidget *> ws) {
        auto *w = new QWidget(parent);
        auto *h = new QHBoxLayout(w);
        h->setContentsMargins(0, 0, 0, 0);
        for (QWidget *x : ws) h->addWidget(x);
        h->addStretch(1);
        return w;
    };
    std::vector<std::pair<QString, QString>> typeOpts;
    for (const auto &[k, l] : slTypes()) typeOpts.push_back({k, t(l)});
    pf->addRow(t("Shows"), comboBox(props, "type", typeOpts));
    auto *textE = new QPlainTextEdit(props);
    textE->setPlaceholderText(t(QString::fromUtf8("Your text…")));
    textE->setMaximumHeight(60);
    connect(textE, &QPlainTextEdit::textChanged, &d, [&] { setO("text", ss(textE->toPlainText())); });
    loaders.push_back([&] { if (Json *o = obj(); o && !textE->hasFocus()) { QSignalBlocker b(textE); textE->setPlainText(pj::str(*o, "text")); } });
    pf->addRow(t("Text"), textE);
    pf->addRow("X / Y %", row(props, {numBox(props, "x", 0, 100, 0.5), numBox(props, "y", 0, 100, 0.5)}));
    pf->addRow("W / H %", row(props, {numBox(props, "w", 1, 100, 0.5), numBox(props, "h", 1, 100, 0.5)}));
    auto *fontRow = row(props, {numBox(props, "size", 10, 600, 1), new QLabel(t("Colour"), props), colorBtn(props, "color")});
    pf->addRow(t("Size"), fontRow);
    auto *alignRow = row(props, {comboBox(props, "align", {{"left", t("Left")}, {"center", t("Centre")}, {"right", t("Right")}}),
                                 comboBox(props, "valign", {{"top", t("Top")}, {"middle", t("Middle")}, {"bottom", t("Bottom")}}), checkBox(props, "bold", t("Bold"))});
    pf->addRow(t("Align"), alignRow);
    auto *lblText = new QLineEdit(props);
    lblText->setPlaceholderText(t("(automatic)"));
    connect(lblText, &QLineEdit::textEdited, &d, [&](const QString &s) { setO("labelText", ss(s)); });
    loaders.push_back([&] { if (Json *o = obj(); o && !lblText->hasFocus()) lblText->setText(pj::str(*o, "labelText")); });
    pf->addRow(row(props, {checkBox(props, "label", t("Label")), lblText, colorBtn(props, "labelColor")}));
    auto *alpha = new QSlider(Qt::Horizontal, props);
    alpha->setRange(0, 20);
    connect(alpha, &QSlider::valueChanged, &d, [&](int x) { setO("bgAlpha", x / 20.0); });
    loaders.push_back([&] { if (Json *o = obj()) { QSignalBlocker b(alpha); alpha->setValue(int(std::round(pj::num(*o, "bgAlpha", 1) * 20))); } });
    pf->addRow(row(props, {checkBox(props, "bgOn", t("Fill")), colorBtn(props, "bg"), alpha}));
    auto *bw = new QSpinBox(props);
    bw->setRange(1, 20);
    connect(bw, &QSpinBox::valueChanged, &d, [&](int x) { setO("borderWidth", x); });
    loaders.push_back([&] { if (Json *o = obj()) { QSignalBlocker b(bw); bw->setValue(pj::integer(*o, "borderWidth", 3)); } });
    pf->addRow(row(props, {checkBox(props, "border", t("Border")), colorBtn(props, "borderColor"), bw}));

    auto objIcon = [](const QString &type) {
        return type == "clock" ? QString::fromUtf8("🕐") : type == "timer" ? QString::fromUtf8("⏱") : type.endsWith("slide") ? QString::fromUtf8("▭") : QString("T");
    };
    render = [&, this] {
        filling = true;
        Json *L = cur();
        if (!L) { filling = false; return; }
        layList->clear();
        for (const auto &l : pj::at(S(), "stageLayouts")) {
            auto *it = new QListWidgetItem(QString::fromUtf8("▣  ") + pj::str(l, "name"));
            it->setData(Qt::UserRole, pj::str(l, "id"));
            layList->addItem(it);
            if (pj::str(l, "id") == layId) layList->setCurrentItem(it);
        }
        objList->clear();
        const Json &objs = pj::at(*L, "objects");
        for (int i = int(objs.size()) - 1; i >= 0; --i) {
            auto *it = new QListWidgetItem(objIcon(pj::str(objs[i], "type")) + "  " + typeName(pj::str(objs[i], "type")));
            it->setData(Qt::UserRole, pj::str(objs[i], "id"));
            objList->addItem(it);
            if (pj::str(objs[i], "id") == objId) objList->setCurrentItem(it);
        }
        if (!lname->hasFocus()) lname->setText(pj::str(*L, "name"));
        lbg->setStyleSheet("background:" + pj::str(*L, "bg", "#000000") + "; border:1px solid #555;");
        Json *o = obj();
        props->setVisible(o);
        if (o) {
            for (auto &f : loaders) f();
            const QString type = pj::str(*o, "type");
            pf->setRowVisible(textE, type == "text");
            pf->setRowVisible(fontRow, !type.endsWith("slide"));
            pf->setRowVisible(alignRow, !type.endsWith("slide"));
        }
        // canvas
        Json s = S();
        canvas->view->setSettings(s);
        canvas->view->setStage({{"layout", ss("custom:" + layId)}, {"custom", *L}, {"message", {{"text", ""}, {"on", false}}}});
        canvas->view->setLive(lastPayload_.is_object() && !pj::str(lastPayload_, "text").isEmpty() ? lastPayload_ : Json::object());
        canvas->refresh();
        filling = false;
    };
    canvas->layout = cur;
    canvas->selected = [] { return objId; };
    canvas->select = [&](const QString &id) {
        if (objId == id) return;
        objId = id;
        render();
    };
    canvas->changed = [&] { render(); };
    canvas->committed = [&] { commitT.start(); };

    connect(layList, &QListWidget::currentItemChanged, &d, [&](QListWidgetItem *it) {
        if (filling || !it) return;
        layId = it->data(Qt::UserRole).toString();
        const Json &o = pj::at(*cur(), "objects");
        objId = o.empty() ? QString() : pj::str(o[0], "id");
        QTimer::singleShot(0, &d, render);
    });
    connect(objList, &QListWidget::currentItemChanged, &d, [&](QListWidgetItem *it) {
        if (filling || !it) return;
        objId = it->data(Qt::UserRole).toString();
        QTimer::singleShot(0, &d, render);
    });
    connect(lname, &QLineEdit::textEdited, &d, [&](const QString &s) {
        if (Json *L = cur()) { (*L)["name"] = ss(s.trimmed().isEmpty() ? t("Layout") : s.trimmed()); commitT.start(); render(); }
    });
    connect(lbg, &QPushButton::clicked, &d, [&] {
        Json *L = cur();
        if (!L) return;
        QColor c = QColorDialog::getColor(QColor(pj::str(*L, "bg", "#000000")), &d);
        if (!c.isValid()) return;
        (*L)["bg"] = ss(c.name());
        commitT.start();
        render();
    });
    connect(slNew, &QPushButton::clicked, &d, [&, this] {
        Json l = slTemplate(t("New layout"));
        layId = pj::str(l, "id");
        objId = pj::str(l["objects"][0], "id");
        pj::arr(S(), "stageLayouts").push_back(l);
        commitT.start();
        render();
    });
    connect(slDup, &QPushButton::clicked, &d, [&, this] {
        Json *L = cur();
        if (!L) return;
        Json c = *L;
        c["id"] = uid();
        c["name"] = ss(pj::str(*L, "name") + " 2");
        for (auto &o : c["objects"]) o["id"] = uid();
        layId = pj::str(c, "id");
        pj::arr(S(), "stageLayouts").push_back(c);
        commitT.start();
        render();
    });
    connect(slDel, &QPushButton::clicked, &d, [&, this] {
        Json *L = cur();
        if (!L || !ask(QString::fromUtf8("Delete the stage layout “%1”?").arg(pj::str(*L, "name")))) return;
        const QString gone = "custom:" + layId;
        Json &all2 = pj::arr(S(), "stageLayouts");
        for (size_t i = 0; i < all2.size(); ++i)
            if (pj::str(all2[i], "id") == layId) { all2.erase(all2.begin() + i); break; }
        screensCfg();
        for (auto &sc : S()["screens"]["stage"]) if (pj::str(sc, "layout") == gone) sc["layout"] = "standard";
        applyScreens();
        if (all2.empty()) { d.accept(); return; }
        layId = pj::str(all2[0], "id");
        objId.clear();
        commitT.start();
        render();
    });
    connect(useAll, &QPushButton::clicked, &d, [&, this] {
        Json *L = cur();
        if (!L) return;
        commitT.stop();
        pushSettings();
        setStageLayout("all", "custom:" + layId);
        Style::toast(&d, pj::str(*L, "name") + QString::fromUtf8(" → ") + t("all stage screens"));
    });
    connect(slAdd, &QPushButton::clicked, &d, [&] {
        QMenu m(&d);
        for (const auto &[k, l] : slTypes()) {
            const QString type = k;
            m.addAction(t(l), &d, [&, type] {
                Json o = slObject(type, {{"x", 30}, {"y", 35}, {"w", 40}, {"h", 25}});
                objId = pj::str(o, "id");
                (*cur())["objects"].push_back(o);
                commitT.start();
                render();
            });
        }
        m.exec(slAdd->mapToGlobal(QPoint(0, slAdd->height())));
    });
    auto move = [&](int dlt) {
        Json *L = cur();
        if (!L) return;
        Json &objs = (*L)["objects"];
        int i = -1;
        for (int k = 0; k < int(objs.size()); ++k) if (pj::str(objs[k], "id") == objId) i = k;
        const int j = i + dlt;
        if (i < 0 || j < 0 || j >= int(objs.size())) return;
        std::swap(objs[i], objs[j]);
        commitT.start();
        render();
    };
    connect(up, &QPushButton::clicked, &d, [move] { move(1); });
    connect(down, &QPushButton::clicked, &d, [move] { move(-1); });
    connect(oDup, &QPushButton::clicked, &d, [&] {
        Json *o = obj();
        if (!o) return;
        Json c = *o;
        c["id"] = uid();
        c["x"] = std::min(90.0, pj::num(*o, "x") + 2);
        c["y"] = std::min(90.0, pj::num(*o, "y") + 2);
        objId = pj::str(c, "id");
        (*cur())["objects"].push_back(c);
        commitT.start();
        render();
    });
    auto delObj = [&] {
        Json *L = cur();
        if (!L || !obj()) return;
        Json &objs = (*L)["objects"];
        for (size_t k = 0; k < objs.size(); ++k)
            if (pj::str(objs[k], "id") == objId) { objs.erase(objs.begin() + k); break; }
        objId = objs.empty() ? QString() : pj::str(objs[0], "id");
        commitT.start();
        render();
    };
    connect(oDel, &QPushButton::clicked, &d, delObj);
    connect(done, &QPushButton::clicked, &d, &QDialog::accept);
    // a clock on the canvas keeps ticking
    QTimer tick;
    tick.setInterval(1000);
    connect(&tick, &QTimer::timeout, canvas->view, qOverload<>(&QWidget::update));
    tick.start();
    render();
    d.exec();
    commitT.stop();
    pushSettings();
    sendStage();
    renderStageScreens();
}
