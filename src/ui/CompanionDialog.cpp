// Companion and Stream Deck: both directions between Pillar and Bitfocus Companion.
//   Stream Deck → Pillar: the Pillar module for Companion talks to Pillar Remote's HTTP API
//                         (this dialog turns Pillar Remote on and shows the address, port and PIN).
//   Pillar → Companion:   macro actions press Companion's buttons and set its custom variables
//                         through Companion's HTTP API (remote/CompanionClient).
#include "ControlWindow.h"

#include "Style.h"
#include "core/I18n.h"
#include "remote/CompanionClient.h"
#include "remote/RemoteServer.h"

#include <QCoreApplication>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QFormLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPointer>
#include <QPushButton>
#include <QSpinBox>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

using I18n::t;

// The module package the installer puts next to Pillar.exe (companion\companion-module-pillar-x.y.z.tgz)
static QString companionModuleFile() {
    QDir dir(QDir(QCoreApplication::applicationDirPath()).filePath("companion"));
    const QStringList f = dir.entryList({"*.tgz"}, QDir::Files, QDir::Name);
    return f.isEmpty() ? QString() : dir.filePath(f.last());
}

void ControlWindow::openCompanion() {
    QDialog d(this);
    d.setObjectName("companionDialog");
    d.setWindowTitle(t("Companion and Stream Deck"));
    d.resize(760, 680);
    auto *v = new QVBoxLayout(&d);
    auto *head = new QHBoxLayout;
    auto *h2 = new QLabel(t("Companion and Stream Deck"), &d);
    h2->setStyleSheet("font-size:14pt; font-weight:700;");
    auto *done = Style::button(t("Done"), QString(), &d, true);
    head->addWidget(h2);
    head->addStretch(1);
    head->addWidget(done);
    v->addLayout(head);
    auto hint = [&d](const QString &html) {
        auto *l = new QLabel(html, &d);
        l->setProperty("hint", true);
        l->setWordWrap(true);
        l->setTextFormat(Qt::RichText);
        l->setOpenExternalLinks(true);
        return l;
    };
    v->addWidget(hint(t("<a style='color:#8fb4ff' href='https://bitfocus.io/companion'>Bitfocus Companion</a> turns a Stream Deck (or a tablet, or an X-keys) into buttons for everything in the service. It works both ways with Pillar.")));

    // ---- Stream Deck → Pillar -------------------------------------------------------------
    auto *inBox = new QGroupBox(t("Stream Deck buttons for Pillar (the Pillar module for Companion)"), &d);
    auto *iv = new QVBoxLayout(inBox);
    const QString moduleFile = companionModuleFile();
    iv->addWidget(new QLabel(QString("<ol style='margin-left:-20px'><li>%1</li><li>%2</li><li>%3</li></ol>")
                                 .arg(t("In Companion, open <b>Modules</b>, click <b>Import module package</b> and choose the Pillar module file below."),
                                      t("Open <b>Connections</b>, add <b>Pillar</b>, and enter this computer's address, the port and the PIN shown here."),
                                      t("Drag Pillar's ready-made buttons from <b>Presets</b> onto your Stream Deck, or use its actions on your own buttons.")),
                             inBox));
    auto *fileRow = new QHBoxLayout;
    auto *fileLab = new QLabel(inBox);
    fileLab->setWordWrap(true);
    fileLab->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *showFile = Style::button(t("Show module file"), t("Open the folder with the module package"), inBox);
    if (moduleFile.isEmpty()) {
        fileLab->setText(t("This copy of Pillar doesn't include the module file. Download it from Pillar's Releases page."));
        showFile->setText(t("Releases page"));
    } else {
        fileLab->setText(QDir::toNativeSeparators(moduleFile));
    }
    fileRow->addWidget(fileLab, 1);
    fileRow->addWidget(showFile);
    iv->addLayout(fileRow);
    auto *remoteStatus = new QLabel(inBox);
    remoteStatus->setObjectName("companionRemoteStatus");
    remoteStatus->setWordWrap(true);
    remoteStatus->setTextInteractionFlags(Qt::TextSelectableByMouse);
    auto *turnOn = Style::button(t("Turn on Pillar Remote"), t("Companion connects to Pillar the same way as the phone app"), inBox);
    auto *remRow = new QHBoxLayout;
    remRow->addWidget(remoteStatus, 1);
    remRow->addWidget(turnOn, 0, Qt::AlignTop);
    iv->addLayout(remRow);
    v->addWidget(inBox);

    // ---- Pillar → Companion ---------------------------------------------------------------
    Json &cfg = pj::obj(S(), "companion");
    auto *outBox = new QGroupBox(t("Pillar presses Companion's buttons (macro actions)"), &d);
    auto *ov = new QVBoxLayout(outBox);
    ov->addWidget(hint(t("A macro, or a slide with <b>Run macro when shown</b>, can press any Companion button or set a custom variable: switch cameras, move PTZ cameras to a preset, unmute a microphone, start recording …")));
    auto *form = new QFormLayout;
    auto *host = new QLineEdit(pj::str(cfg, "host", "127.0.0.1"), outBox);
    host->setObjectName("companionHost");
    host->setPlaceholderText(t("127.0.0.1 (this computer) or the Companion computer's address"));
    auto *port = new QSpinBox(outBox);
    port->setObjectName("companionPort");
    port->setRange(1, 65535);
    port->setValue(int(pj::num(cfg, "port", 8000)));
    auto *test = Style::button(t("Test connection"), QString(), outBox);
    test->setObjectName("companionTest");
    auto *status = new QLabel(outBox);
    status->setObjectName("companionStatus");
    status->setWordWrap(true);
    auto *hp = new QHBoxLayout;
    hp->addWidget(port);
    hp->addWidget(test);
    hp->addWidget(status, 1);
    form->addRow(t("Computer"), host);
    form->addRow(t("Port"), hp);
    ov->addLayout(form);
    auto *tryRow = new QHBoxLayout;
    auto spin = [&](const QString &prefix, int lo, int def) {
        auto *s = new QSpinBox(outBox);
        s->setRange(lo, 99);
        s->setValue(def);
        s->setPrefix(prefix + " ");
        tryRow->addWidget(s);
        return s;
    };
    tryRow->addWidget(new QLabel(t("Button"), outBox));
    QSpinBox *pg = spin(t("Page"), 1, 1), *rw = spin(t("Row"), 0, 0), *cl = spin(t("Column"), 0, 0);
    auto *press = Style::button(t("Press"), t("Press this Companion button now"), outBox);
    auto *mk = Style::button(QString::fromUtf8("＋ ") + t("Macro"), t("Make a macro that presses this button (it shows in the Macros panel)"), outBox);
    tryRow->addWidget(press);
    tryRow->addStretch(1);
    tryRow->addWidget(mk);
    ov->addLayout(tryRow);
    ov->addWidget(hint(t("Companion shows a button's place as page/row/column: 1/0/0 is page 1's top-left button. In Companion, turn on <b>Settings ▸ Protocols ▸ HTTP Remote Control</b>. Companion's web page is on port 8000 unless you changed it.")));
    v->addWidget(outBox);
    v->addStretch(1);

    auto save = [&] {
        cfg["host"] = ss(host->text().trimmed().isEmpty() ? QString("127.0.0.1") : host->text().trimmed());
        cfg["port"] = port->value();
        companion()->setSettings(cfg);
        saveSoon();
    };
    auto paintRemote = [&, this] {
        const Json info = remote_->info();
        const bool on = pj::boolean(info, "on");
        turnOn->setVisible(!on);
        if (!on) {
            remoteStatus->setText(t("Pillar Remote is off, so Companion can't connect yet."));
            remoteStatus->setStyleSheet("color:#e5a50a;");
            return;
        }
        QStringList a;
        for (const auto &x : pj::at(info, "addresses")) a << "<b>" + pj::str(x, "address").toHtmlEscaped() + "</b>";
        remoteStatus->setStyleSheet(QString());
        remoteStatus->setText(QString("%1 %2<br>%3 <b>%4</b> &nbsp; %5 <b>%6</b>")
                                  .arg(t("In Companion, enter address"), a.isEmpty() ? QString("<b>127.0.0.1</b>") : a.join(" / "), t("Port"))
                                  .arg(pj::integer(info, "port"))
                                  .arg(t("PIN"), pj::str(remoteCfg(), "pin").toHtmlEscaped()) +
                              "<br><span style='color:#8d939c'>" + t("Use 127.0.0.1 when Companion runs on this computer.") + "</span>");
    };
    connect(turnOn, &QPushButton::clicked, &d, [&, this] {
        remoteCfg()["enabled"] = true;
        saveSoon();
        applyRemote();
        QTimer::singleShot(150, &d, paintRemote);
    });
    connect(showFile, &QPushButton::clicked, &d, [moduleFile] {
        if (moduleFile.isEmpty()) QDesktopServices::openUrl(QUrl("https://github.com/jaredmatthewsmall-alt/pillar/releases"));
        else QDesktopServices::openUrl(QUrl::fromLocalFile(QFileInfo(moduleFile).absolutePath()));
    });
    connect(host, &QLineEdit::editingFinished, &d, save);
    connect(port, &QSpinBox::editingFinished, &d, save);
    connect(test, &QPushButton::clicked, &d, [&] {
        save();
        status->setStyleSheet(QString());
        status->setText(t(QString::fromUtf8("Checking…")));
        QPointer<QLabel> st = status;
        companion()->test([st](bool ok, const QString &msg) {
            if (!st) return;
            st->setText(t(msg));
            st->setStyleSheet(ok ? "color:#3fb950;" : "color:#e5a50a;");
        });
    });
    connect(press, &QPushButton::clicked, &d, [&] {
        save();
        QPointer<QLabel> st = status;
        const QString where = QString("%1/%2/%3").arg(pg->value()).arg(rw->value()).arg(cl->value());
        companion()->button(pg->value(), rw->value(), cl->value(), "press", 1, [st, where](bool ok, const QString &msg) {
            if (!st) return;
            st->setText(ok ? t("Pressed") + " " + where : t(msg));
            st->setStyleSheet(ok ? "color:#3fb950;" : "color:#e5a50a;");
        });
    });
    connect(mk, &QPushButton::clicked, &d, [&, this] {
        save();
        const std::string id = uid();
        const QString where = QString("%1/%2/%3").arg(pg->value()).arg(rw->value()).arg(cl->value());
        pj::arr(st(), "macros").push_back({{"id", id}, {"name", ss("Companion " + where)}, {"color", "#5b2a86"},
                                           {"actions", Json::array({{{"type", "companionPress"}, {"page", pg->value()}, {"row", rw->value()}, {"column", cl->value()}, {"op", "press"}}})}});
        saveSoon();
        renderMacros();
        d.accept();
        QTimer::singleShot(0, this, [this, id] { editMacro(QString::fromStdString(id)); });
    });
    connect(done, &QPushButton::clicked, &d, [&] { save(); d.accept(); });
    paintRemote();
    d.exec();
}
