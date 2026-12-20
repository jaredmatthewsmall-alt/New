// NDI, Spout and Blackmagic outputs: send the live output to OBS (or vMix, a TriCaster, NDI Studio
// Monitor…) over the network with NDI, to programs on this computer with Spout, or out of a Blackmagic DeckLink card, with an optional transparent
// background or fill and key for putting the words over cameras.
#include "ControlWindow.h"

#include "Style.h"
#include "core/I18n.h"
#include "output/ScreenManager.h"
#include "output/VideoOutputs.h"

#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QFormLayout>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPainter>
#include <QPushButton>
#include <QRegularExpression>
#include <QStandardItemModel>
#include <QStackedWidget>
#include <QTimer>
#include <QVBoxLayout>

using I18n::t;

namespace {

// A status line from the outputs, in the interface language
QString statusText(const QString &s) {
    static const QRegularExpression rx("^On the network · (\\d+) receivers$");
    const QRegularExpressionMatch m = rx.match(s);
    if (m.hasMatch()) return t("On the network") + QString::fromUtf8(" · ") + t(QString("%1 receivers").arg(m.captured(1)));
    return t(s);
}

// The output's last frame on a checkerboard, so a transparent background shows as one
QPixmap previewOf(const QImage &frame, QSize box) {
    QPixmap pm(box);
    pm.fill(QColor("#101317"));
    if (frame.isNull()) return pm;
    QPainter p(&pm);
    const QSize s = frame.size().scaled(box, Qt::KeepAspectRatio);
    const QRect r((box.width() - s.width()) / 2, (box.height() - s.height()) / 2, s.width(), s.height());
    for (int y = r.top(); y < r.bottom(); y += 10)
        for (int x = r.left(); x < r.right(); x += 10)
            p.fillRect(QRect(x, y, 10, 10).intersected(r), ((x - r.left()) / 10 + (y - r.top()) / 10) % 2 ? QColor("#3a3f47") : QColor("#2a2e34"));
    p.setRenderHint(QPainter::SmoothPixmapTransform);
    p.drawImage(r, frame);
    return pm;
}

}  // namespace

void ControlWindow::openVideoOutputs() {
    QDialog d(this);
    d.setWindowTitle(t("NDI, Spout, Syphon and Blackmagic outputs"));
    d.resize(940, 620);
    auto *v = new QVBoxLayout(&d);
    auto *head = new QHBoxLayout;
    auto *h2 = new QLabel(t("NDI, Spout, Syphon and Blackmagic outputs"), &d);
    h2->setStyleSheet("font-size:14pt; font-weight:700;");
    auto *done = Style::button(t("Done"), QString(), &d, true);
    head->addWidget(h2);
    head->addStretch(1);
    head->addWidget(done);
    v->addLayout(head);
    auto *intro = new QLabel(t("Each output sends what's live on the main projector, at its own size. Use NDI for OBS and other video programs on your network, Spout on Windows or Syphon on Mac for programs on this computer, or a Blackmagic DeckLink card for SDI and HDMI."), &d);
    intro->setProperty("hint", true);
    intro->setWordWrap(true);
    v->addWidget(intro);
    auto *body = new QHBoxLayout;
    v->addLayout(body, 1);

    // left: the outputs
    auto *left = new QVBoxLayout;
    auto *list = new QListWidget(&d);
    auto *addNdi = Style::button(QString::fromUtf8("＋ NDI"), t("Add an NDI output (for OBS, vMix, …)"), &d);
    auto *addSp = Style::button(QString::fromUtf8("＋ Spout"), t("Add a Spout output (shares the picture with programs on this computer)"), &d);
#ifdef PILLAR_SYPHON
    auto *addSyphon = Style::button(QString::fromUtf8("＋ Syphon"), t("Add a Syphon output for local Mac apps"), &d);
#endif
    auto *addDl = Style::button(QString::fromUtf8("＋ Blackmagic"), t("Add a Blackmagic DeckLink output"), &d);
    auto *addRow = new QHBoxLayout;
    addRow->setSpacing(4);
    addRow->addWidget(addNdi);
    addRow->addWidget(addSp);
#ifdef PILLAR_SYPHON
    addRow->addWidget(addSyphon);
#endif
    addRow->addWidget(addDl);
    left->addLayout(addRow);
    left->addWidget(list, 1);
    auto *leftW = new QWidget(&d);
    leftW->setLayout(left);
    leftW->setFixedWidth(330);
    body->addWidget(leftW);

    // right: the selected output
    auto *rightStack = new QStackedWidget(&d);
    auto *empty = new QLabel(t("Add an output with ＋ NDI, ＋ Spout, ＋ Syphon or ＋ Blackmagic."), rightStack);
    empty->setAlignment(Qt::AlignCenter);
    empty->setProperty("hint", true);
    rightStack->addWidget(empty);
    auto *rightW = new QWidget(rightStack);
    rightStack->addWidget(rightW);
    body->addWidget(rightStack, 1);
    auto *right = new QVBoxLayout(rightW);
    auto *nameRow = new QHBoxLayout;
    auto *on = new QCheckBox(rightW);
    on->setToolTip(t("Turn this output on or off"));
    auto *name = new QLineEdit(rightW);
    name->setStyleSheet("font-size:13pt; font-weight:600;");
    auto *remove = Style::button(t("Remove"), QString(), rightW);
    remove->setProperty("danger", true);
    nameRow->addWidget(on);
    nameRow->addWidget(name, 1);
    nameRow->addWidget(remove);
    right->addLayout(nameRow);
    auto *status = new QLabel(rightW);
    status->setWordWrap(true);
    right->addWidget(status);
    auto *preview = new QLabel(rightW);
    preview->setFixedSize(384, 216);
    right->addWidget(preview, 0, Qt::AlignLeft);
    auto *form = new QFormLayout;
    // NDI
    auto *ndiName = new QLineEdit(rightW);
    ndiName->setPlaceholderText("Pillar");
    auto *res = new QComboBox(rightW);
    for (auto [k, l] : {std::pair{"1280x720", "1280 × 720 (720p)"}, std::pair{"1920x1080", "1920 × 1080 (1080p)"}, std::pair{"3840x2160", "3840 × 2160 (4K)"},
                        std::pair{"1080x1920", "1080 × 1920 (portrait)"}})
        res->addItem(QString::fromUtf8(l), QString(k));
    auto *fps = new QComboBox(rightW);
    for (const char *f : {"23.976", "24", "25", "29.97", "30", "50", "59.94", "60"}) fps->addItem(f, QString(f));
    auto *alpha = new QCheckBox(t("Transparent background (send the words alone, to lay over cameras)"), rightW);
    // DeckLink
    auto *device = new QComboBox(rightW);
    auto *mode = new QComboBox(rightW);
    auto *key = new QComboBox(rightW);
    key->addItem(t("Off"), "off");
    key->addItem(t("Fill and key (two outputs, for a vision mixer's keyer)"), "external");
    key->addItem(t("Key over the card's own input"), "internal");
    form->addRow(t("NDI name"), ndiName);
    form->addRow(t("Size"), res);
    form->addRow(t("Frame rate"), fps);
    form->addRow(QString(), alpha);
    form->addRow(t("Card"), device);
    form->addRow(t("Video mode"), mode);
    form->addRow(t("Keying"), key);
    right->addLayout(form);
    auto *help = new QLabel(rightW);
    help->setProperty("hint", true);
    help->setWordWrap(true);
    help->setTextFormat(Qt::RichText);
    help->setOpenExternalLinks(true);
    right->addWidget(help);
    right->addStretch(1);

    VideoOutputs *vo = screens_->videoOutputs();
    QString why;
    const QList<DeckLinkDevice> cards = DeckLink::available(&why) ? DeckLink::devices() : QList<DeckLinkDevice>();
    const QString deckLinkWhy = why;
    static QString sel;
    auto outputs = [this]() -> Json & {
        Json &o = S()["videoOutputs"];
        if (!o.is_array()) o = Json::array();
        return o;
    };
    auto find = [&](const QString &id) -> Json * {
        for (auto &o : outputs()) if (pj::str(o, "id") == id) return &o;
        return nullptr;
    };
    if (!find(sel)) sel = outputs().empty() ? QString() : pj::str(outputs()[0], "id");

    bool filling = false;
    std::function<void()> render, paintStatus;
    paintStatus = [&] {
        Json *o = find(sel);
        if (!o) return;
        const bool running = vo->running(sel);
        status->setText((running ? QString::fromUtf8("● ") : QString::fromUtf8("○ ")) + statusText(vo->status(sel)));
        status->setStyleSheet(running ? "color:#5fd38d; font-weight:600;" : (pj::boolean(*o, "enabled", true) ? "color:#ff8a80;" : "color:#8d939c;"));
        preview->setPixmap(previewOf(vo->lastFrame(sel), preview->size()));
        for (int i = 0; i < list->count(); ++i) {
            QListWidgetItem *it = list->item(i);
            const QString id = it->data(Qt::UserRole).toString();
            it->setForeground(vo->running(id) ? QColor("#e8eaee") : QColor("#8d939c"));
        }
    };
    render = [&] {
        filling = true;
        list->clear();
        for (const auto &o : outputs()) {
            const QString id = pj::str(o, "id");
            const QString kind = pj::str(o, "kind", "ndi");
            const QString sub = kind == "decklink" ? (pj::str(o, "device").isEmpty() ? t("Blackmagic") : pj::str(o, "device")) + QString::fromUtf8(" · ") + pj::str(o, "mode", "1080p29.97")
                              : kind == "spout"    ? QString("Spout · %1 · %2").arg(pj::str(o, "spoutName", "Pillar"), pj::str(o, "resolution", "1920x1080"))
                              : kind == "syphon"   ? QString("Syphon · %1 · %2").arg(pj::str(o, "syphonName", "Pillar"), pj::str(o, "resolution", "1920x1080"))
                                                   : QString("NDI · %1 · %2").arg(pj::str(o, "ndiName", "Pillar"), pj::str(o, "resolution", "1920x1080"));
            auto *it = new QListWidgetItem(pj::str(o, "name") + "\n" + sub);
            it->setData(Qt::UserRole, id);
            list->addItem(it);
            if (id == sel) list->setCurrentItem(it);
        }
        Json *o = find(sel);
        rightStack->setCurrentIndex(o ? 1 : 0);
        if (!o) { filling = false; return; }
        const QString kind = pj::str(*o, "kind", "ndi");
        const bool dl = kind == "decklink", spout = kind == "spout", syphon = kind == "syphon";
        on->setChecked(pj::boolean(*o, "enabled", true));
        name->setText(pj::str(*o, "name"));
        for (QWidget *w : {static_cast<QWidget *>(ndiName), static_cast<QWidget *>(res), static_cast<QWidget *>(fps), static_cast<QWidget *>(alpha)}) form->setRowVisible(w, !dl);
        for (QWidget *w : {static_cast<QWidget *>(device), static_cast<QWidget *>(mode), static_cast<QWidget *>(key)}) form->setRowVisible(w, dl);
        if (auto *nl = qobject_cast<QLabel *>(form->labelForField(ndiName))) nl->setText(spout ? t("Spout name") : syphon ? t("Syphon name") : t("NDI name"));
        if (spout || syphon) {
            ndiName->setText(pj::str(*o, spout ? "spoutName" : "syphonName"));
            res->setCurrentIndex(std::max(0, res->findData(pj::str(*o, "resolution", "1920x1080"))));
            fps->setCurrentIndex(std::max(0, fps->findData(pj::str(*o, "fps", "30"))));
            alpha->setChecked(pj::boolean(*o, "alpha"));
            if (spout) {
                QString swhy;
                const bool have = Spout::available(&swhy);
                help->setText((have ? QString() : "<b>" + t(swhy).toHtmlEscaped() + "</b><br>") +
                              t("Spout shares the picture through the graphics card with programs on this computer, with no delay and no network. In OBS: install the Spout2 plugin, then add a source ▸ Spout2 Capture and pick the name above. Resolume, TouchDesigner and MadMapper read it too, transparency included.") +
                              QString::fromUtf8("<br><a style='color:#8fb4ff' href='https://spout.zeal.co'>spout.zeal.co</a> · "
                                                "<a style='color:#8fb4ff' href='https://github.com/Off-World-Live/obs-spout2-plugin'>OBS Spout2 plugin</a>"));
            } else {
#ifdef PILLAR_SYPHON
                QString swhy;
                const bool have = Syphon::available(&swhy);
                help->setText((have ? QString() : "<b>" + t(swhy).toHtmlEscaped() + "</b><br>") +
                              t("Syphon shares the picture with apps on this Mac. In OBS, add a Syphon Client source and choose the server name above. Transparency is preserved.") +
                              QString::fromUtf8("<br><a style='color:#8fb4ff' href='https://syphon.info/'>syphon.info</a>"));
#else
                help->setText(t("Syphon output is only available on macOS."));
#endif
            }
        } else if (!dl) {
            ndiName->setText(pj::str(*o, "ndiName"));
            res->setCurrentIndex(std::max(0, res->findData(pj::str(*o, "resolution", "1920x1080"))));
            fps->setCurrentIndex(std::max(0, fps->findData(pj::str(*o, "fps", "29.97"))));
            alpha->setChecked(pj::boolean(*o, "alpha"));
            QString nwhy;
            const bool have = Ndi::available(&nwhy);
            help->setText((have ? QString() : "<b>" + t(nwhy).toHtmlEscaped() + "</b><br>") +
                          t("In OBS: install the DistroAV plugin (it adds NDI to OBS), then add a source ▸ NDI Source and pick “COMPUTER (name)”. For a transparent background, turn on the option above; OBS keeps it.") +
                          QString::fromUtf8("<br><a style='color:#8fb4ff' href='https://ndi.video/tools/'>ndi.video/tools</a> · "
                                            "<a style='color:#8fb4ff' href='https://github.com/DistroAV/DistroAV'>DistroAV</a><br><small>NDI® is a registered trademark of Vizrt NDI AB.</small>"));
        } else {
            const QString cur = pj::str(*o, "device");
            device->clear();
            device->addItem(t("First Blackmagic card found"), QString());
            for (const auto &c : cards) device->addItem(c.name, c.name);
            if (!cur.isEmpty() && device->findData(cur) < 0) device->addItem(cur + QString::fromUtf8(" — ") + t("not connected"), cur);
            device->setCurrentIndex(std::max(0, device->findData(cur)));
            const DeckLinkDevice *card = nullptr;
            for (const auto &c : cards)
                if (c.name == cur || (cur.isEmpty() && !card)) card = &c;
            mode->clear();
            const QString curMode = pj::str(*o, "mode", "1080p29.97");
            if (card)
                for (const auto &m : card->modes) mode->addItem(m.name, m.name);
            if (mode->findData(curMode) < 0) mode->addItem(curMode, curMode);
            mode->setCurrentIndex(std::max(0, mode->findData(curMode)));
            key->setCurrentIndex(std::max(0, key->findData(pj::str(*o, "key", "off"))));
            if (auto *m = qobject_cast<QStandardItemModel *>(key->model())) {
                m->item(1)->setEnabled(!card || card->keyExternal);
                m->item(2)->setEnabled(!card || card->keyInternal);
            }
            help->setText((deckLinkWhy.isEmpty() ? QString() : "<b>" + t(deckLinkWhy).toHtmlEscaped() + "</b><br>") +
                          t("Fill and key sends the picture on one connector and its shape on the next, for the downstream keyer on an ATEM or another vision mixer (set its key to pre-multiplied). Off sends the full picture with the background.") +
                          QString::fromUtf8("<br><a style='color:#8fb4ff' href='https://www.blackmagicdesign.com/support/family/capture-and-playback'>blackmagicdesign.com/support</a>"));
        }
        remove->setEnabled(true);
        filling = false;
        paintStatus();
    };
    auto apply = [&, this] {
        saveSoon();
        screens_->setSettings(S());
        render();
    };
    auto edit = [&](const char *k, const Json &val) {
        if (filling) return;
        Json *o = find(sel);
        if (!o || (*o)[k] == val) return;
        (*o)[k] = val;
        apply();
    };
    auto add = [&](const QString &kind) {
        Json o = VideoOutputs::defaults(kind);
        const std::string id = uid();
        o["id"] = id;
        int n = 1;
        for (const auto &x : outputs()) if (pj::str(x, "kind", "ndi") == kind) ++n;
        o["name"] = ss(QString("%1 %2").arg(kind == "ndi" ? "NDI" : kind == "spout" ? "Spout" : "Blackmagic").arg(n));
        if (kind == "ndi") o["ndiName"] = ss(n == 1 ? QString("Pillar") : QString("Pillar %1").arg(n));
        else if (kind == "spout") o["spoutName"] = ss(n == 1 ? QString("Pillar") : QString("Pillar %1").arg(n));
        else if (kind == "syphon") o["syphonName"] = ss(n == 1 ? QString("Pillar") : QString("Pillar %1").arg(n));
        else if (!cards.isEmpty()) o["device"] = ss(cards[0].name);
        outputs().push_back(o);
        sel = qs(id);
        apply();
    };
    connect(addNdi, &QPushButton::clicked, &d, [&] { add("ndi"); });
    connect(addDl, &QPushButton::clicked, &d, [&] { add("decklink"); });
    connect(addSp, &QPushButton::clicked, &d, [&] { add("spout"); });
#ifdef PILLAR_SYPHON
    connect(addSyphon, &QPushButton::clicked, &d, [&] { add("syphon"); });
#endif
    connect(list, &QListWidget::currentItemChanged, &d, [&](QListWidgetItem *it) {
        if (filling || !it) return;
        sel = it->data(Qt::UserRole).toString();
        QTimer::singleShot(0, &d, render);
    });
    connect(on, &QCheckBox::toggled, &d, [&](bool b) { edit("enabled", b); });
    connect(name, &QLineEdit::editingFinished, &d, [&] {
        const QString n = name->text().trimmed();
        if (!n.isEmpty()) edit("name", ss(n));
    });
    connect(ndiName, &QLineEdit::editingFinished, &d, [&] {
        Json *o = find(sel);
        const QString kind = o ? pj::str(*o, "kind") : QString();
        edit(kind == "spout" ? "spoutName" : kind == "syphon" ? "syphonName" : "ndiName", ss(ndiName->text().trimmed()));
    });
    connect(res, &QComboBox::activated, &d, [&] { edit("resolution", ss(res->currentData().toString())); });
    connect(fps, &QComboBox::activated, &d, [&] { edit("fps", ss(fps->currentData().toString())); });
    connect(alpha, &QCheckBox::toggled, &d, [&](bool b) { edit("alpha", b); });
    connect(device, &QComboBox::activated, &d, [&] { edit("device", ss(device->currentData().toString())); });
    connect(mode, &QComboBox::activated, &d, [&] { edit("mode", ss(mode->currentData().toString())); });
    connect(key, &QComboBox::activated, &d, [&] { edit("key", ss(key->currentData().toString())); });
    connect(remove, &QPushButton::clicked, &d, [&, this] {
        Json *o = find(sel);
        if (!o || !ask(QString::fromUtf8("Remove “%1”?").arg(pj::str(*o, "name")))) return;
        Json &l = outputs();
        for (size_t i = 0; i < l.size(); ++i)
            if (pj::str(l[i], "id") == sel) { l.erase(l.begin() + i); break; }
        sel = l.empty() ? QString() : pj::str(l[0], "id");
        apply();
    });
    auto conn = connect(vo, &VideoOutputs::statusChanged, &d, [&] { paintStatus(); });
    QTimer previewTimer;
    previewTimer.setInterval(500);
    connect(&previewTimer, &QTimer::timeout, &d, [&] { paintStatus(); });
    previewTimer.start();
    connect(done, &QPushButton::clicked, &d, &QDialog::accept);
    render();
    d.exec();
    disconnect(conn);
}
