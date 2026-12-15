// Audio and Dante: where media sound plays (a Dante Virtual Soundcard channel pair sends it onto the
// Dante network), sound brought in from Dante (or any input) and passed through to an output, and
// the Dante Virtual Soundcard set-up that makes both work.
#include "ControlWindow.h"

#include "Style.h"
#include "audio/AudioRouting.h"
#include "core/I18n.h"

#include <algorithm>
#include <cmath>
#include <functional>

#include <QCheckBox>
#include <QComboBox>
#include <QDesktopServices>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QPainter>
#include <QPointer>
#include <QProcess>
#include <QPushButton>
#include <QRegularExpression>
#include <QScrollArea>
#include <QSlider>
#include <QTimer>
#include <QUrl>
#include <QVBoxLayout>

using I18n::t;

namespace {

// A level meter that falls back slowly, like a desk's
class Meter : public QWidget {
public:
    explicit Meter(QWidget *parent) : QWidget(parent) { setFixedSize(120, 8); }
    void push(float peak) {
        level_ = std::max(peak, level_ * 0.82f);
        update();
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter p(this);
        p.fillRect(rect(), QColor("#22262c"));
        // in decibels, -60 … 0
        const float db = level_ > 0.001f ? 20.f * std::log10(level_) : -60.f;
        const int w = int(width() * std::clamp((db + 60.f) / 60.f, 0.f, 1.f));
        p.fillRect(QRect(0, 0, w, height()), db > -3 ? QColor("#e5534b") : db > -12 ? QColor("#fdc906") : QColor("#3fb950"));
    }

private:
    float level_ = 0;
};

// Device lists: Dante devices are marked and listed first, the saved device stays shown when it's missing
void fillDevices(QComboBox *c, bool input, const QString &savedId, const QString &savedName, const QString &noneText) {
    QSignalBlocker b(c);
    c->clear();
    c->addItem(noneText, QString());
    auto list = input ? AudioDevices::inputs() : AudioDevices::outputs();
    std::stable_sort(list.begin(), list.end(), [](const QAudioDevice &a, const QAudioDevice &b) { return AudioDevices::isDante(a) && !AudioDevices::isDante(b); });
    int pick = 0;
    for (const QAudioDevice &d : list) {
        QString label = d.description();
        if (AudioDevices::isDante(d)) label = QString::fromUtf8("◆ ") + label;
        label += QString::fromUtf8(" · ") + t(QString("%1 ch").arg(AudioDevices::channels(d)));
        c->addItem(label, AudioDevices::key(d));
        c->setItemData(c->count() - 1, d.description(), Qt::UserRole + 1);
        c->setItemData(c->count() - 1, AudioDevices::channels(d), Qt::UserRole + 2);
        if (!savedId.isEmpty() && AudioDevices::key(d) == savedId) pick = c->count() - 1;
    }
    if (!pick && !savedName.isEmpty()) {
        for (int i = 1; i < c->count(); ++i)
            if (c->itemData(i, Qt::UserRole + 1).toString() == savedName) pick = i;
        if (!pick) {
            c->addItem(savedName + "  " + t("(not found)"), savedId);
            c->setItemData(c->count() - 1, savedName, Qt::UserRole + 1);
            c->setItemData(c->count() - 1, 2, Qt::UserRole + 2);
            pick = c->count() - 1;
        }
    }
    c->setCurrentIndex(pick);
}

// Channel choices: pairs (1–2, 3–4, …) or single channels for a mono source
void fillChannels(QComboBox *c, int channels, bool singles, int current) {
    QSignalBlocker b(c);
    c->clear();
    channels = std::max(channels, singles ? 1 : 2);
    for (int ch = 1; ch <= channels; ch += singles ? 1 : 2) {
        c->addItem(singles || ch == channels ? QString::number(ch) : QString::fromUtf8("%1–%2").arg(ch).arg(ch + 1), ch);
        if (ch == current || (!singles && current == ch + 1)) c->setCurrentIndex(c->count() - 1);
    }
}

QString programPath(const QStringList &candidates) {
    for (const QString &p : candidates)
        if (QFileInfo::exists(p)) return p;
    return QString();
}

// Status lines from the router, in the interface language
QString audioStatus(const QString &s) {
    static const QRegularExpression passing("^Passing (.+) (\\S+) → (.+) (\\S+)$");
    QRegularExpressionMatch m = passing.match(s);
    if (m.hasMatch())
        return t("Passing through") + QString::fromUtf8(": %1 %2 → %3 %4").arg(m.captured(1), m.captured(2), m.captured(3), m.captured(4));
    static const QRegularExpression missing("^Can't find “(.+)”$");
    m = missing.match(s);
    if (m.hasMatch()) return t("Can't find") + QString::fromUtf8(" “%1” — ").arg(m.captured(1)) + t("is Dante Virtual Soundcard running?");
    return t(s);
}

}  // namespace

void ControlWindow::openAudio() {
    QDialog d(this);
    d.setWindowTitle(t("Audio and Dante"));
    d.resize(900, 720);
    auto *v = new QVBoxLayout(&d);
    auto *head = new QHBoxLayout;
    auto *h2 = new QLabel(t("Audio and Dante"), &d);
    h2->setStyleSheet("font-size:14pt; font-weight:700;");
    auto *refresh = Style::button(t("Refresh devices"), t("Look for sound devices again (after starting Dante Virtual Soundcard or plugging in an adapter)"), &d);
    auto *done = Style::button(t("Done"), QString(), &d, true);
    head->addWidget(h2);
    head->addStretch(1);
    head->addWidget(refresh);
    head->addWidget(done);
    v->addLayout(head);
    auto *intro = new QLabel(t("Send Pillar's media sound to Dante, and bring sound in from Dante. Dante Virtual Soundcard and Dante adapters show up here as sound devices, marked ◆."), &d);
    intro->setProperty("hint", true);
    intro->setWordWrap(true);
    v->addWidget(intro);

    auto *scroll = new QScrollArea(&d);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    auto *page = new QWidget(scroll);
    scroll->setWidget(page);
    v->addWidget(scroll, 1);
    auto *pv = new QVBoxLayout(page);
    pv->setContentsMargins(0, 0, 6, 0);

    Json &audio = pj::obj(S(), "audio");

    // ---- media sound out ----
    auto *outBox = new QGroupBox(t("Media sound (videos, songs, sound cues)"), page);
    auto *og = new QGridLayout(outBox);
    auto *mediaDev = new QComboBox(outBox);
    mediaDev->setObjectName("audioMediaDevice");
    auto *mediaNow = new QLabel(outBox);
    mediaNow->setProperty("hint", true);
    mediaNow->setWordWrap(true);
    auto *mediaHint = new QLabel(t("To send it onto the Dante network, choose a Dante Virtual Soundcard device (for example “DVS Transmit 1-2”), then route those channels to the sound desk in Dante Controller. Media sound plays on the first two channels of the device you choose."), outBox);
    mediaHint->setProperty("hint", true);
    mediaHint->setWordWrap(true);
    og->addWidget(new QLabel(t("Play through"), outBox), 0, 0);
    og->addWidget(mediaDev, 0, 1);
    og->addWidget(mediaNow, 1, 1);
    og->addWidget(mediaHint, 2, 0, 1, 2);
    og->setColumnStretch(1, 1);
    pv->addWidget(outBox);

    // ---- sound in ----
    auto *inBox = new QGroupBox(t("Sound coming in (from Dante or any input)"), page);
    auto *iv = new QVBoxLayout(inBox);
    auto *inHint = new QLabel(t("Each route plays a channel pair of an input (say the desk's mix, arriving on Dante channels 1–2) out of a channel pair of an output: speakers in a side room, a recording computer, or back onto Dante."), inBox);
    inHint->setProperty("hint", true);
    inHint->setWordWrap(true);
    iv->addWidget(inHint);
    auto *routesW = new QWidget(inBox);
    auto *routesL = new QVBoxLayout(routesW);
    routesL->setContentsMargins(0, 0, 0, 0);
    iv->addWidget(routesW);
    auto *addRoute = Style::button(QString::fromUtf8("＋ ") + t("Add an input route"), QString(), inBox);
    auto *addRow = new QHBoxLayout;
    addRow->addWidget(addRoute);
    addRow->addStretch(1);
    iv->addLayout(addRow);
    pv->addWidget(inBox);

    // ---- Dante Virtual Soundcard ----
    auto *dvsBox = new QGroupBox(t("Dante Virtual Soundcard"), page);
    auto *dv = new QVBoxLayout(dvsBox);
    auto *found = new QLabel(dvsBox);
    found->setWordWrap(true);
    found->setObjectName("audioDanteFound");
    dv->addWidget(found);
    auto *tips = new QLabel(dvsBox);
    tips->setWordWrap(true);
    tips->setTextFormat(Qt::RichText);
    tips->setOpenExternalLinks(true);
    tips->setText("<ol style='margin-left:-20px'>" +
                  QString("<li>%1</li>").arg(t("In Dante Virtual Soundcard choose <b>WDM</b> (not ASIO): Pillar uses Windows sound devices.")) +
                  QString("<li>%1</li>").arg(t("Set the number of channels under Settings ▸ Audio channels (2 to 64 each way). Windows then shows them as devices like “DVS Transmit 1-2” and “DVS Receive 1-2”.")) +
                  QString("<li>%1</li>").arg(t("Run everything at 48 kHz, like the Dante network: in Windows Sound settings, set each DVS device's format to 48000 Hz.")) +
                  QString("<li>%1</li>").arg(t("In Dante Controller, route the desk's channels to this computer's receive channels, and this computer's transmit channels to the desk.")) +
                  QString("<li>%1</li>").arg(t("Use a wired network (gigabit). Set DVS latency to 4 ms or more if you hear clicks.")) + "</ol>" +
                  "<a style='color:#8fb4ff' href='https://www.getdante.com/products/software-essentials/dante-virtual-soundcard/'>Dante Virtual Soundcard</a> · "
                  "<a style='color:#8fb4ff' href='https://www.getdante.com/products/software-essentials/dante-controller/'>Dante Controller</a>");
    dv->addWidget(tips);
    auto *progRow = new QHBoxLayout;
    const QString pf = QDir::fromNativeSeparators(qEnvironmentVariable("ProgramFiles", "C:/Program Files"));
    const QString pf86 = QDir::fromNativeSeparators(qEnvironmentVariable("ProgramFiles(x86)", "C:/Program Files (x86)"));
    const QString controller = programPath({pf86 + "/Audinate/Dante Controller/DanteController.exe", pf + "/Audinate/Dante Controller/DanteController.exe"});
    const QString dvsApp = programPath({pf + "/Audinate/Dante Virtual Soundcard/DanteVirtualSoundcard.exe", pf86 + "/Audinate/Dante Virtual Soundcard/DanteVirtualSoundcard.exe",
                                        pf + "/Audinate/Dante Virtual Soundcard/dvs.exe"});
    auto launchBtn = [&](const QString &label, const QString &path) {
        auto *b = Style::button(label, path.isEmpty() ? t("Not installed on this computer") : path, dvsBox);
        b->setEnabled(!path.isEmpty());
        connect(b, &QPushButton::clicked, &d, [path] { QProcess::startDetached(path, {}); });
        progRow->addWidget(b);
    };
    launchBtn(t("Open Dante Controller"), controller);
    launchBtn(t("Open Dante Virtual Soundcard"), dvsApp);
#ifdef Q_OS_WIN
    auto *sound = Style::button(t("Windows sound settings"), t("Set the sample rate of each device (Properties ▸ Advanced)"), dvsBox);
    connect(sound, &QPushButton::clicked, &d, [] { QProcess::startDetached("control.exe", {"mmsys.cpl"}); });
    progRow->addWidget(sound);
#endif
    progRow->addStretch(1);
    dv->addLayout(progRow);
    pv->addWidget(dvsBox);
    pv->addStretch(1);

    auto routes = [&]() -> Json & { return pj::arr(audio, "routes"); };
    auto apply = [this] { pushSettings(); };
    QList<QPair<QString, QPointer<Meter>>> meters;
    QList<QPair<QString, QPointer<QLabel>>> statuses;

    auto paintFound = [&] {
        QStringList ins, outs;
        for (const auto &dev : AudioDevices::inputs())
            if (AudioDevices::isDante(dev)) ins << QString("%1 (%2)").arg(dev.description()).arg(t(QString("%1 ch").arg(AudioDevices::channels(dev))));
        for (const auto &dev : AudioDevices::outputs())
            if (AudioDevices::isDante(dev)) outs << QString("%1 (%2)").arg(dev.description()).arg(t(QString("%1 ch").arg(AudioDevices::channels(dev))));
        if (ins.isEmpty() && outs.isEmpty()) {
            found->setText("<span style='color:#e5a50a'>" + t("No Dante sound devices found. Start Dante Virtual Soundcard (in WDM mode), then press Refresh devices.").toHtmlEscaped() + "</span>");
        } else {
            found->setText("<span style='color:#3fb950'>" + t("Found Dante devices").toHtmlEscaped() + "</span><br>" +
                           (outs.isEmpty() ? QString() : t("To Dante").toHtmlEscaped() + ": " + outs.join(", ").toHtmlEscaped() + "<br>") +
                           (ins.isEmpty() ? QString() : t("From Dante").toHtmlEscaped() + ": " + ins.join(", ").toHtmlEscaped()));
        }
        const QString now = audioRouter()->mediaDeviceName();
        mediaNow->setText(t("Playing through now") + ": " + (now.isEmpty() ? t("no sound device") : now));
    };

    std::function<void()> rebuild;
    rebuild = [&] {
        fillDevices(mediaDev, false, pj::str(audio, "mediaDevice"), pj::str(audio, "mediaDeviceName"), t("The system's default"));
        meters.clear();
        statuses.clear();
        while (QLayoutItem *it = routesL->takeAt(0)) {
            if (it->widget()) it->widget()->deleteLater();
            delete it;
        }
        if (routes().empty()) {
            auto *none = new QLabel(t("No input routes yet."), routesW);
            none->setProperty("hint", true);
            routesL->addWidget(none);
        }
        for (const Json &r : routes()) {
            const QString id = pj::str(r, "id");
            auto *card = new QFrame(routesW);
            card->setObjectName("audioRoute");
            card->setStyleSheet("#audioRoute { border:1px solid #30353d; border-radius:6px; }");
            auto *g = new QGridLayout(card);
            auto *on = new QCheckBox(card);
            on->setChecked(pj::boolean(r, "enabled", true));
            on->setToolTip(t("Turn this route on or off"));
            auto *name = new QLineEdit(pj::str(r, "name"), card);
            name->setPlaceholderText(t("Name"));
            auto *meter = new Meter(card);
            auto *del = Style::button(t("Remove"), QString(), card);
            del->setProperty("danger", true);
            auto *top = new QHBoxLayout;
            top->addWidget(on);
            top->addWidget(name, 1);
            top->addWidget(meter);
            top->addWidget(del);
            g->addLayout(top, 0, 0, 1, 4);

            auto *inDev = new QComboBox(card);
            auto *inCh = new QComboBox(card);
            auto *mono = new QCheckBox(t("Mono"), card);
            mono->setChecked(pj::boolean(r, "mono"));
            mono->setToolTip(t("Take one channel and play it on both sides"));
            auto *outDev = new QComboBox(card);
            auto *outCh = new QComboBox(card);
            auto *gain = new QSlider(Qt::Horizontal, card);
            gain->setRange(0, 200);
            gain->setValue(int(std::lround(pj::num(r, "gain", 1) * 100)));
            auto *gainLbl = new QLabel(QString("%1%").arg(gain->value()), card);
            gainLbl->setFixedWidth(44);
            fillDevices(inDev, true, pj::str(r, "inDevice"), pj::str(r, "inDeviceName"), t("Choose an input…"));
            fillDevices(outDev, false, pj::str(r, "outDevice"), pj::str(r, "outDeviceName"), t("Choose an output…"));
            fillChannels(inCh, inDev->currentData(Qt::UserRole + 2).toInt(), mono->isChecked(), int(pj::num(r, "inChannel", 1)));
            fillChannels(outCh, outDev->currentData(Qt::UserRole + 2).toInt(), false, int(pj::num(r, "outChannel", 1)));
            g->addWidget(new QLabel(t("From"), card), 1, 0);
            g->addWidget(inDev, 1, 1);
            g->addWidget(new QLabel(t("channels"), card), 1, 2);
            auto *inChRow = new QHBoxLayout;
            inChRow->addWidget(inCh);
            inChRow->addWidget(mono);
            g->addLayout(inChRow, 1, 3);
            g->addWidget(new QLabel(t("To"), card), 2, 0);
            g->addWidget(outDev, 2, 1);
            g->addWidget(new QLabel(t("channels"), card), 2, 2);
            g->addWidget(outCh, 2, 3);
            g->addWidget(new QLabel(t("Level"), card), 3, 0);
            auto *gainRow = new QHBoxLayout;
            gainRow->addWidget(gain, 1);
            gainRow->addWidget(gainLbl);
            g->addLayout(gainRow, 3, 1);
            auto *st = new QLabel(card);
            st->setWordWrap(true);
            st->setProperty("hint", true);
            g->addWidget(st, 4, 0, 1, 4);
            g->setColumnStretch(1, 1);
            routesL->addWidget(card);
            meters.append({id, meter});
            statuses.append({id, st});

            auto edit = [this, &routes, id](const char *key, const Json &val) {
                if (Json *o = pj::findById(routes(), ss(id))) { (*o)[key] = val; pushSettings(); }
            };
            connect(on, &QCheckBox::toggled, &d, [=](bool c) { edit("enabled", c); });
            connect(name, &QLineEdit::editingFinished, &d, [=] { edit("name", ss(name->text().trimmed())); });
            connect(gain, &QSlider::valueChanged, &d, [=](int val) {
                gainLbl->setText(QString("%1%").arg(val));
                edit("gain", val / 100.0);
            });
            connect(inDev, qOverload<int>(&QComboBox::currentIndexChanged), &d, [=] {
                fillChannels(inCh, inDev->currentData(Qt::UserRole + 2).toInt(), mono->isChecked(), 1);
                if (Json *o = pj::findById(routes(), ss(id))) {
                    (*o)["inDevice"] = ss(inDev->currentData().toString());
                    (*o)["inDeviceName"] = ss(inDev->currentData(Qt::UserRole + 1).toString());
                    (*o)["inChannel"] = 1;
                    pushSettings();
                }
            });
            connect(outDev, qOverload<int>(&QComboBox::currentIndexChanged), &d, [=] {
                fillChannels(outCh, outDev->currentData(Qt::UserRole + 2).toInt(), false, 1);
                if (Json *o = pj::findById(routes(), ss(id))) {
                    (*o)["outDevice"] = ss(outDev->currentData().toString());
                    (*o)["outDeviceName"] = ss(outDev->currentData(Qt::UserRole + 1).toString());
                    (*o)["outChannel"] = 1;
                    pushSettings();
                }
            });
            connect(inCh, qOverload<int>(&QComboBox::currentIndexChanged), &d, [=] { edit("inChannel", inCh->currentData().toInt()); });
            connect(outCh, qOverload<int>(&QComboBox::currentIndexChanged), &d, [=] { edit("outChannel", outCh->currentData().toInt()); });
            connect(mono, &QCheckBox::toggled, &d, [=](bool m) {
                const int cur = inCh->currentData().toInt();
                fillChannels(inCh, inDev->currentData(Qt::UserRole + 2).toInt(), m, cur);
                if (Json *o = pj::findById(routes(), ss(id))) {
                    (*o)["mono"] = m;
                    (*o)["inChannel"] = inCh->currentData().toInt();
                    pushSettings();
                }
            });
            connect(del, &QPushButton::clicked, &d, [this, &routes, &rebuild, id] {
                Json &rs = routes();
                for (auto it = rs.begin(); it != rs.end(); ++it)
                    if (pj::str(*it, "id") == id) { rs.erase(it); break; }
                pushSettings();
                QTimer::singleShot(0, rebuild);
            });
        }
        paintFound();
    };

    connect(mediaDev, qOverload<int>(&QComboBox::currentIndexChanged), &d, [&] {
        audio["mediaDevice"] = ss(mediaDev->currentData().toString());
        audio["mediaDeviceName"] = ss(mediaDev->currentData(Qt::UserRole + 1).toString());
        apply();
        paintFound();
    });
    connect(addRoute, &QPushButton::clicked, &d, [&] {
        // a sensible start: the first Dante input to the system's default output
        Json r = {{"id", uid()}, {"name", ss(t(QString("Input %1").arg(routes().size() + 1)))}, {"enabled", true}, {"inChannel", 1}, {"outChannel", 1}, {"gain", 1.0}, {"mono", false}};
        for (const auto &dev : AudioDevices::inputs())
            if (AudioDevices::isDante(dev)) { r["inDevice"] = ss(AudioDevices::key(dev)); r["inDeviceName"] = ss(dev.description()); break; }
        routes().push_back(r);
        apply();
        rebuild();
    });
    connect(refresh, &QPushButton::clicked, &d, [&] { audioRouter()->setSettings(Json()); apply(); rebuild(); });
    connect(audioRouter(), &AudioRouter::devicesChanged, &d, [&] { rebuild(); });
    connect(done, &QPushButton::clicked, &d, &QDialog::accept);

    QTimer tick;
    tick.setInterval(60);
    int n = 0;
    connect(&tick, &QTimer::timeout, &d, [&] {
        const bool text = (++n % 8) == 1;
        for (auto &m : meters) {
            AudioRoute *r = audioRouter()->route(m.first);
            if (m.second) m.second->push(r ? r->level() : 0);
        }
        if (text)
            for (auto &s : statuses) {
                if (!s.second) continue;
                const QString raw = audioRouter()->status(s.first);
                s.second->setText(audioStatus(raw));
                s.second->setStyleSheet(raw.startsWith("Passing") ? "color:#3fb950;" : raw == "Off" ? QString() : "color:#e5a50a;");
            }
    });
    rebuild();
    tick.start();
    d.exec();
}
