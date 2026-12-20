// Screen Configuration: audience screens (projectors) and stage screens, which display each one
// goes to, its resolution or stage layout, and a map of the connected displays.
#include "ControlWindow.h"

#include "Style.h"
#include "core/I18n.h"
#include "core/Themes.h"
#include "output/ScreenManager.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QMouseEvent>
#include <QPainter>
#include <QPushButton>
#include <QVBoxLayout>

using I18n::t;

namespace {

class DisplayMap : public QWidget {
public:
    std::function<void(const QString &key)> onPick;
    QList<DisplayInfo> displays;
    QHash<QString, QStringList> who;   // display key -> screen names
    QString selected;                  // display key of the selected screen

    explicit DisplayMap(QWidget *parent) : QWidget(parent) {
        setMinimumHeight(170);
        setCursor(Qt::PointingHandCursor);
    }

protected:
    QList<std::pair<QRectF, const DisplayInfo *>> rects() const {
        QList<std::pair<QRectF, const DisplayInfo *>> out;
        if (displays.isEmpty()) return out;
        QRect all;
        for (const auto &d : displays) all = all.united(d.bounds);
        const double k = std::min((width() - 30.0) / all.width(), (height() - 30.0) / all.height());
        const double ox = (width() - all.width() * k) / 2, oy = (height() - all.height() * k) / 2;
        for (const auto &d : displays)
            out.append({QRectF(ox + (d.bounds.x() - all.x()) * k + 2, oy + (d.bounds.y() - all.y()) * k + 2, d.bounds.width() * k - 4, d.bounds.height() * k - 4), &d});
        return out;
    }
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.setRenderHint(QPainter::Antialiasing);
        p.fillRect(rect(), QColor("#101317"));
        for (const auto &[r, d] : rects()) {
            const bool sel = d->key == selected;
            p.setPen(QPen(sel ? QColor("#fdc906") : QColor("#3a414c"), sel ? 2.5 : 1));
            p.setBrush(d->control ? QColor("#1b1f25") : QColor("#0b3275"));
            p.drawRoundedRect(r, 6, 6);
            QFont f = font();
            f.setPixelSize(int(std::min(r.height() * 0.35, 40.0)));
            f.setBold(true);
            p.setFont(f);
            p.setPen(QColor(255, 255, 255, 70));
            p.drawText(r, Qt::AlignCenter, QString::number(d->index));
            QFont s = font();
            s.setPointSizeF(8);
            p.setFont(s);
            p.setPen(QColor("#c3c7ce"));
            p.drawText(r.adjusted(6, 4, -6, -4), Qt::AlignTop | Qt::AlignLeft,
                       QString("%1×%2%3").arg(d->size.width()).arg(d->size.height()).arg(d->primary ? QString::fromUtf8(" · ") + t("primary") : QString()));
            QStringList names = who.value(d->key);
            if (d->control) names << t("Pillar controls");
            p.setPen(QColor("#ffffff"));
            p.drawText(r.adjusted(6, 4, -6, -4), Qt::AlignBottom | Qt::AlignLeft | Qt::TextWordWrap, names.join("\n"));
        }
    }
    void mousePressEvent(QMouseEvent *e) override {
        for (const auto &[r, d] : rects())
            if (r.contains(e->position()) && onPick) { onPick(d->key); return; }
    }
};

}  // namespace

void ControlWindow::openScreens() {
    QDialog d(this);
    d.setWindowTitle(t("Screen Configuration"));
    d.resize(980, 600);
    auto *v = new QVBoxLayout(&d);
    auto *head = new QHBoxLayout;
    auto *h2 = new QLabel(t("Screen Configuration"), &d);
    h2->setStyleSheet("font-size:14pt; font-weight:700;");
    auto *idL = new QLabel(t("Identify:"), &d);
    idL->setProperty("hint", true);
    auto *ident = Style::button(t("Screens"), QString(), &d);
    auto *video = Style::button(t(QString::fromUtf8("Video outputs…")), t("Send the live output to OBS and other programs over NDI or Spout, or out of a Blackmagic card"), &d);
    auto *done = Style::button(t("Done"), QString(), &d, true);
    head->addWidget(h2);
    head->addStretch(1);
    head->addWidget(idL);
    head->addWidget(ident);
    head->addSpacing(12);
    head->addWidget(video);
    head->addWidget(done);
    v->addLayout(head);
    auto *body = new QHBoxLayout;
    v->addLayout(body, 1);

    // left: groups and lists
    auto *left = new QVBoxLayout;
    auto grpRow = [&](const QString &title, QCheckBox *&sw, QPushButton *&add, const QString &tip) {
        auto *r = new QHBoxLayout;
        sw = new QCheckBox(&d);
        sw->setToolTip(t("Turn these screens on or off"));
        auto *l = new QLabel("<b>" + title + "</b>", &d);
        add = Style::iconButton(QString::fromUtf8("＋"), tip, &d);
        r->addWidget(sw);
        r->addWidget(l);
        r->addStretch(1);
        r->addWidget(add);
        left->addLayout(r);
    };
    QCheckBox *grpA, *grpS;
    QPushButton *addA, *addS;
    grpRow(t("Audience"), grpA, addA, t("Add an audience screen"));
    auto *audList = new QListWidget(&d);
    left->addWidget(audList, 1);
    grpRow(t("Stage"), grpS, addS, t("Add a stage screen"));
    auto *stgList = new QListWidget(&d);
    left->addWidget(stgList, 1);
    auto *leftW = new QWidget(&d);
    leftW->setLayout(left);
    leftW->setFixedWidth(300);
    body->addWidget(leftW);

    // right: the selected screen
    auto *rightW = new QWidget(&d);
    auto *right = new QVBoxLayout(rightW);
    auto *nameRow = new QHBoxLayout;
    auto *name = new QLineEdit(rightW);
    name->setStyleSheet("font-size:13pt; font-weight:600;");
    auto *remove = Style::button(t("Remove screen"), QString(), rightW);
    remove->setProperty("danger", true);
    nameRow->addWidget(name, 1);
    nameRow->addWidget(remove);
    right->addLayout(nameRow);
    auto *info = new QLabel(rightW);
    info->setProperty("hint", true);
    right->addWidget(info);
    auto *ml = new QLabel(t(QString::fromUtf8("Your displays — click one to send this screen there")).toUpper(), rightW);
    ml->setProperty("sublabel", true);
    right->addWidget(ml);
    auto *map = new DisplayMap(rightW);
    right->addWidget(map, 1);
    auto *form = new QFormLayout;
    auto *disp = new QComboBox(rightW);
    auto *res = new QComboBox(rightW);
    auto *lay = new QComboBox(rightW);
    form->addRow(t("Output"), disp);
    form->addRow(t("Resolution"), res);
    form->addRow(t("Stage layout"), lay);
    right->addLayout(form);
    auto *hint = new QLabel(t(QString::fromUtf8("“Automatic” picks the next free display that isn't showing the Pillar controls. “Window” opens a normal window, which is handy for testing on one screen.")), rightW);
    hint->setProperty("hint", true);
    hint->setWordWrap(true);
    right->addWidget(hint);
    body->addWidget(rightW, 1);

    static QString scrSel;
    auto findScreen = [this](const QString &id, QString *group) -> Json * {
        screensCfg();
        for (const char *g : {"audience", "stage"})
            for (auto &sc : S()["screens"][g])
                if (pj::str(sc, "id") == id) {
                    if (group) *group = g;
                    return &sc;
                }
        return nullptr;
    };
    if (!findScreen(scrSel, nullptr)) {
        const Json cfg = screensCfg();
        scrSel = pj::at(cfg, "audience").empty() ? QString() : pj::str(pj::at(cfg, "audience")[0], "id");
    }

    bool filling = false;
    std::function<void()> render;
    render = [&, this] {
        filling = true;
        const QList<DisplayInfo> displays = screens_->displays();
        const QHash<QString, QString> targets = screens_->targets();
        grpA->setChecked(outputOpen_);
        grpS->setChecked(stageOpen_);
        auto where = [&](const QString &id) -> QString {
            const QString tg = targets.value(id);
            if (tg == "window") return t("Window");
            for (const auto &dd : displays) if (dd.key == tg) return t("Display") + " " + QString::number(dd.index);
            return t("Automatic");
        };
        auto resLabel = [](const QString &r) {
            if (r.isEmpty() || r == "auto") return t("Matches display");
            return QString(r).replace("x", QString::fromUtf8(" × "));
        };
        const auto layouts = allLayouts();
        auto layName = [&](const QString &k) {
            for (const auto &[a, b] : layouts) if (a == k) return b;
            return t("Stage");
        };
        const Json cfg = screensCfg();
        for (auto [list, g] : {std::pair{audList, "audience"}, std::pair{stgList, "stage"}}) {
            list->clear();
            for (const auto &sc : pj::at(cfg, g)) {
                const QString id = pj::str(sc, "id");
                const QString subT = QString(g) == "audience" ? resLabel(pj::str(sc, "resolution", "auto")) : layName(pj::str(sc, "layout", "standard"));
                auto *it = new QListWidgetItem(pj::str(sc, "name") + "\n" + subT + QString::fromUtf8(" · ") + where(id));
                it->setData(Qt::UserRole, id);
                list->addItem(it);
                if (id == scrSel) list->setCurrentItem(it);
            }
        }
        QString g;
        Json *s = findScreen(scrSel, &g);
        rightW->setVisible(s);
        if (!s) { filling = false; return; }
        name->setText(pj::str(*s, "name"));
        info->setText((g == "audience" ? t("Audience screen") : t("Stage screen")) + QString::fromUtf8(" · ") + t("currently") + " " + where(scrSel));
        disp->clear();
        disp->addItem(t("Automatic"), "auto");
        disp->addItem(t("Window (for testing)"), "window");
        for (const auto &dd : displays) disp->addItem(dd.label + (dd.control ? QString::fromUtf8(" — ") + t("Pillar controls") : QString()), dd.key);
        const Json &dv = pj::at(*s, "display");
        disp->setCurrentIndex(std::max(0, disp->findData(dv.is_null() ? QString("auto") : pj::toQString(dv))));
        form->setRowVisible(res, g == "audience");
        form->setRowVisible(lay, g == "stage");
        res->clear();
        for (const auto &[k, l] : Themes::resolutions()) res->addItem(t(l), k);
        res->setCurrentIndex(std::max(0, res->findData(pj::str(*s, "resolution", "auto"))));
        lay->clear();
        for (const auto &[k, l] : layouts) lay->addItem(l, k);
        lay->setCurrentIndex(std::max(0, lay->findData(pj::str(*s, "layout", "standard"))));
        remove->setEnabled(!(g == "audience" && pj::at(cfg, "audience").size() <= 1));
        map->displays = displays;
        map->who.clear();
        for (const char *gg : {"audience", "stage"})
            for (const auto &sc : pj::at(cfg, gg)) map->who[targets.value(pj::str(sc, "id"))] << pj::str(sc, "name");
        map->selected = targets.value(scrSel);
        map->update();
        filling = false;
    };
    auto apply = [&, this] {
        applyScreens();
        // windows open a moment later; show where things went
        QTimer::singleShot(200, &d, render);
        render();
    };

    for (auto *list : {audList, stgList})
        connect(list, &QListWidget::currentItemChanged, &d, [&](QListWidgetItem *it) {
            if (filling || !it) return;
            scrSel = it->data(Qt::UserRole).toString();
            QTimer::singleShot(0, &d, render);
        });
    connect(grpA, &QCheckBox::toggled, &d, [&, this](bool on) { if (!filling) setGroup("audience", on); });
    connect(grpS, &QCheckBox::toggled, &d, [&, this](bool on) { if (!filling) setGroup("stage", on); });
    auto conn = connect(screens_, &ScreenManager::groupChanged, &d, [&] { QTimer::singleShot(0, &d, render); });
    auto conn2 = connect(screens_, &ScreenManager::displaysChanged, &d, [&] { QTimer::singleShot(0, &d, render); });
    auto add = [&, this](const char *g) {
        screensCfg();
        Json &list = S()["screens"][g];
        const int n = int(list.size()) + 1;
        const std::string id = uid();
        if (QString(g) == "audience")
            list.push_back({{"id", id}, {"name", ss(t("Screen") + " " + QString::number(n))}, {"display", nullptr}, {"resolution", "auto"}});
        else
            list.push_back({{"id", id}, {"name", ss(t("Stage Screen") + " " + QString::number(n))}, {"display", nullptr}, {"layout", "standard"}});
        scrSel = qs(id);
        apply();
    };
    connect(addA, &QPushButton::clicked, &d, [add] { add("audience"); });
    connect(addS, &QPushButton::clicked, &d, [add] { add("stage"); });
    connect(name, &QLineEdit::editingFinished, &d, [&] {
        Json *s = findScreen(scrSel, nullptr);
        if (!s) return;
        const QString n = name->text().trimmed().isEmpty() ? t("Screen") : name->text().trimmed();
        if (pj::str(*s, "name") == n) return;
        (*s)["name"] = ss(n);
        apply();
    });
    // choosing where a screen goes means "show it there": switch its group on if it was off
    auto turnOn = [&, this] {
        QString g;
        if (!findScreen(scrSel, &g)) return;
        if (g == "stage" ? !stageOpen_ : !outputOpen_) setGroup(g == "stage" ? "stage" : "audience", true);
    };
    connect(disp, &QComboBox::activated, &d, [&] {
        Json *s = findScreen(scrSel, nullptr);
        if (!s) return;
        const QString val = disp->currentData().toString();
        (*s)["display"] = val == "auto" ? Json() : Json(ss(val));
        apply();
        turnOn();
    });
    connect(res, &QComboBox::activated, &d, [&] {
        if (Json *s = findScreen(scrSel, nullptr)) { (*s)["resolution"] = ss(res->currentData().toString()); apply(); }
    });
    connect(lay, &QComboBox::activated, &d, [&] {
        if (Json *s = findScreen(scrSel, nullptr)) { (*s)["layout"] = ss(lay->currentData().toString()); apply(); }
    });
    map->onPick = [&, this](const QString &key) {
        Json *s = findScreen(scrSel, nullptr);
        if (!s) return;
        for (const auto &dd : map->displays)
            if (dd.key == key && dd.control && !ask("This display shows the Pillar controls. Send this screen there anyway? It will cover the controls.")) return;
        (*s)["display"] = ss(key);
        apply();
        turnOn();
    };
    connect(remove, &QPushButton::clicked, &d, [&, this] {
        QString g;
        Json *s = findScreen(scrSel, &g);
        if (!s || !ask(QString::fromUtf8("Remove “%1”?").arg(pj::str(*s, "name")))) return;
        Json &list = S()["screens"][ss(g)];
        for (size_t i = 0; i < list.size(); ++i)
            if (pj::str(list[i], "id") == scrSel) { list.erase(list.begin() + i); break; }
        const Json &aud = S()["screens"]["audience"];
        scrSel = aud.empty() ? QString() : pj::str(aud[0], "id");
        apply();
    });
    connect(ident, &QPushButton::clicked, &d, [this] { screens_->identify(); });
    connect(video, &QPushButton::clicked, &d, [this] { openVideoOutputs(); });
    connect(done, &QPushButton::clicked, &d, &QDialog::accept);
    render();
    d.exec();
    disconnect(conn);
    disconnect(conn2);
    renderStageScreens();
}
