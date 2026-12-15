// Lighting (QLC+): connect to QLC+'s web interface, see its functions and virtual console, try them,
// and make macros that change the lights.
#include "ControlWindow.h"

#include "Style.h"
#include "core/I18n.h"
#include "remote/QlcClient.h"

#include <QCheckBox>
#include <QDialog>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPushButton>
#include <QRegularExpression>
#include <QSpinBox>
#include <QTimer>
#include <QVBoxLayout>

using I18n::t;

namespace {

QString qlcStatus(const QString &s) {
    static const QRegularExpression conn("^Connected to QLC\\+ at (.+)$"), ing("^Connecting to (.+)…$");
    QRegularExpressionMatch m = conn.match(s);
    if (m.hasMatch()) return t("Connected to QLC+ at") + " " + m.captured(1);
    m = ing.match(s);
    if (m.hasMatch()) return t("Connecting to") + " " + m.captured(1) + QString::fromUtf8("…");
    return t(s);
}

}  // namespace

void ControlWindow::openLighting() {
    QDialog d(this);
    d.setWindowTitle(t("Lighting (QLC+)"));
    d.resize(860, 640);
    auto *v = new QVBoxLayout(&d);
    auto *head = new QHBoxLayout;
    auto *h2 = new QLabel(t("Lighting (QLC+)"), &d);
    h2->setStyleSheet("font-size:14pt; font-weight:700;");
    auto *done = Style::button(t("Done"), QString(), &d, true);
    head->addWidget(h2);
    head->addStretch(1);
    head->addWidget(done);
    v->addLayout(head);
    auto *intro = new QLabel(t("Connect to QLC+ and your macros can change the lights: start and stop its scenes, chasers and shows, press its virtual console buttons, move its sliders, step its cue lists and set DMX channels."), &d);
    intro->setProperty("hint", true);
    intro->setWordWrap(true);
    v->addWidget(intro);

    Json &q = pj::obj(S(), "qlc");
    auto *conBox = new QGroupBox(t("Connection"), &d);
    auto *form = new QFormLayout(conBox);
    auto *on = new QCheckBox(t("Connect to QLC+"), conBox);
    on->setObjectName("qlcOn");
    on->setChecked(pj::boolean(q, "enabled"));
    auto *host = new QLineEdit(pj::str(q, "host", "127.0.0.1"), conBox);
    host->setPlaceholderText(t("127.0.0.1 (this computer) or the lighting computer's address"));
    auto *port = new QSpinBox(conBox);
    port->setRange(1, 65535);
    port->setValue(int(pj::num(q, "port", 9999)));
    auto *user = new QLineEdit(pj::str(q, "user"), conBox);
    user->setPlaceholderText(t("Only if QLC+ was started with --web-auth"));
    auto *pass = new QLineEdit(pj::str(q, "password"), conBox);
    pass->setEchoMode(QLineEdit::Password);
    auto *status = new QLabel(conBox);
    status->setWordWrap(true);
    auto *reconnect = Style::button(t("Connect again"), t("Reconnect and read QLC+'s functions and widgets again"), conBox);
    auto *statusRow = new QHBoxLayout;
    statusRow->addWidget(status, 1);
    statusRow->addWidget(reconnect);
    form->addRow(on);
    form->addRow(t("Computer"), host);
    form->addRow(t("Port"), port);
    form->addRow(t("User name"), user);
    form->addRow(t("Password"), pass);
    form->addRow(statusRow);
    v->addWidget(conBox);

    // what QLC+ has: try it, or make a macro of it
    auto *lists = new QHBoxLayout;
    auto column = [&](const QString &title, QListWidget *&list, QPushButton *&a, QPushButton *&b, QPushButton *&mk, const QString &aText, const QString &bText) {
        auto *g = new QGroupBox(title, &d);
        auto *gv = new QVBoxLayout(g);
        list = new QListWidget(g);
        gv->addWidget(list, 1);
        auto *row = new QHBoxLayout;
        a = Style::button(aText, QString(), g);
        b = bText.isEmpty() ? nullptr : Style::button(bText, QString(), g);
        mk = Style::button(QString::fromUtf8("＋ ") + t("Macro"), t("Make a macro that does this (it shows in the Macros panel)"), g);
        row->addWidget(a);
        if (b) row->addWidget(b);
        row->addStretch(1);
        row->addWidget(mk);
        gv->addLayout(row);
        lists->addWidget(g, 1);
    };
    QListWidget *fnList = nullptr, *wList = nullptr;
    QPushButton *fnStart, *fnStop, *fnMacro, *wPress, *wNone, *wMacro;
    column(t("Functions"), fnList, fnStart, fnStop, fnMacro, t("Start"), t("Stop"));
    column(t("Virtual console"), wList, wPress, wNone, wMacro, t("Press"), QString());
    fnList->setObjectName("qlcFunctions");
    wList->setObjectName("qlcWidgets");
    v->addLayout(lists, 1);

    auto *help = new QLabel(&d);
    help->setWordWrap(true);
    help->setTextFormat(Qt::RichText);
    help->setOpenExternalLinks(true);
    help->setProperty("hint", true);
    help->setText(t("Turn on QLC+'s web access: start it with <b>qlcplus --web</b> (on Windows, add <b>--web</b> to the end of the shortcut's Target, after the closing quote). QLC+ then listens on port 9999. Buttons and sliders only answer in Operate mode (the ▶ button in QLC+, or start it with <b>--operate</b> as well). For QLC+ on another computer, enter that computer's address; allow port 9999 through its firewall.") +
                  "<br><a style='color:#8fb4ff' href='https://docs.qlcplus.org/v4/advanced/web-interface'>" + t("QLC+ web interface") + "</a>");
    v->addWidget(help);

    auto save = [&] {
        q["enabled"] = on->isChecked();
        q["host"] = ss(host->text().trimmed().isEmpty() ? QString("127.0.0.1") : host->text().trimmed());
        q["port"] = port->value();
        q["user"] = ss(user->text());
        q["password"] = ss(pass->text());
        pushSettings();
    };
    auto paint = [&] {
        const QString s = qlc()->status();
        status->setText(qlcStatus(s));
        status->setStyleSheet(qlc()->connected() ? "color:#3fb950;" : s == "Off" ? QString() : "color:#e5a50a;");
        const int fsel = fnList->currentItem() ? fnList->currentItem()->data(Qt::UserRole).toInt() : -1;
        const int wsel = wList->currentItem() ? wList->currentItem()->data(Qt::UserRole).toInt() : -1;
        fnList->clear();
        for (const auto &f : qlc()->functions()) {
            auto *it = new QListWidgetItem(f.type.isEmpty() ? f.name : f.name + QString::fromUtf8("  ·  ") + t(f.type), fnList);
            it->setData(Qt::UserRole, f.id);
            it->setData(Qt::UserRole + 1, f.name);
            if (f.id == fsel) fnList->setCurrentItem(it);
        }
        wList->clear();
        static const QStringList usable = {"Button", "Slider", "Cue list", "Audio Triggers"};
        for (const auto &w : qlc()->widgets()) {
            if (!w.type.isEmpty() && !usable.contains(w.type)) continue;
            auto *it = new QListWidgetItem(w.type.isEmpty() ? w.name : w.name + QString::fromUtf8("  ·  ") + t(w.type), wList);
            it->setData(Qt::UserRole, w.id);
            it->setData(Qt::UserRole + 1, w.name);
            it->setData(Qt::UserRole + 2, w.type);
            if (w.id == wsel) wList->setCurrentItem(it);
        }
        for (QPushButton *b : {fnStart, fnStop, fnMacro}) b->setEnabled(qlc()->connected() && fnList->count());
        for (QPushButton *b : {wPress, wMacro}) b->setEnabled(qlc()->connected() && wList->count());
    };
    auto newMacro = [this, &d](const QString &name, const Json &action) {
        const std::string id = uid();
        pj::arr(st(), "macros").push_back({{"id", id}, {"name", ss(name)}, {"color", "#7a4a00"}, {"actions", Json::array({action})}});
        saveSoon();
        renderMacros();
        d.accept();
        QTimer::singleShot(0, this, [this, id] { editMacro(QString::fromStdString(id)); });
    };

    connect(on, &QCheckBox::toggled, &d, save);
    connect(host, &QLineEdit::editingFinished, &d, save);
    connect(port, &QSpinBox::editingFinished, &d, save);
    connect(user, &QLineEdit::editingFinished, &d, save);
    connect(pass, &QLineEdit::editingFinished, &d, save);
    connect(reconnect, &QPushButton::clicked, &d, [&] { save(); qlc()->setSettings(Json()); pushSettings(); });
    connect(qlc(), &QlcClient::statusChanged, &d, paint);
    connect(qlc(), &QlcClient::listsChanged, &d, paint);
    connect(fnStart, &QPushButton::clicked, &d, [&] { if (auto *it = fnList->currentItem()) qlc()->function(it->data(Qt::UserRole).toInt(), "start"); });
    connect(fnStop, &QPushButton::clicked, &d, [&] { if (auto *it = fnList->currentItem()) qlc()->function(it->data(Qt::UserRole).toInt(), "stop"); });
    connect(fnList, &QListWidget::itemDoubleClicked, &d, [&](QListWidgetItem *it) { qlc()->function(it->data(Qt::UserRole).toInt(), "toggle"); });
    connect(wPress, &QPushButton::clicked, &d, [&] {
        auto *it = wList->currentItem();
        if (!it) return;
        const int id = it->data(Qt::UserRole).toInt();
        const QString type = it->data(Qt::UserRole + 2).toString();
        if (type == "Cue list") { qlc()->widget(id, "NEXT"); return; }
        qlc()->widget(id, "255");
        if (type != "Slider") QTimer::singleShot(200, qlc(), [q = qlc(), id] { q->widget(id, "0"); });
    });
    connect(fnMacro, &QPushButton::clicked, &d, [&] {
        if (auto *it = fnList->currentItem())
            newMacro(it->data(Qt::UserRole + 1).toString(), {{"type", "qlcFunction"}, {"function", it->data(Qt::UserRole).toInt()}, {"functionName", ss(it->data(Qt::UserRole + 1).toString())}, {"mode", "toggle"}});
    });
    connect(wMacro, &QPushButton::clicked, &d, [&] {
        if (auto *it = wList->currentItem()) {
            const QString type = it->data(Qt::UserRole + 2).toString();
            newMacro(it->data(Qt::UserRole + 1).toString(), {{"type", "qlcWidget"}, {"widget", it->data(Qt::UserRole).toInt()}, {"widgetName", ss(it->data(Qt::UserRole + 1).toString())},
                                                            {"widgetType", ss(type)}, {"value", type == "Slider" ? "255" : type == "Cue list" ? "NEXT" : "press"}});
        }
    });
    connect(done, &QPushButton::clicked, &d, [&] { save(); d.accept(); });
    paint();
    d.exec();
}
