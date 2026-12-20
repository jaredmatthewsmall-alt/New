// Media Inspector: size, colour and playback settings of a picture or video.
// Properties live on the media file in its folder (file.props), so a picture or video looks the
// same wherever it's used. Playlist items keep a copy as a fallback.
#include "ControlWindow.h"

#include "MediaPropsEditor.h"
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
    Style::fitToScreen(&d, 1100, 640);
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

    auto *tabs = new MediaPropsEditor(split);
    split->addWidget(tabs);
    split->setStretchFactor(0, 1);
    split->setSizes({700, 380});
    tabs->setPosition([&eng] { return eng.position(); });

    std::function<void()> changedFn;
    auto load = [&] { tabs->setProps(P, isVideo); };
    connect(tabs, &MediaPropsEditor::changed, &d, [&] {
        P = tabs->props();
        changedFn();
    });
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
