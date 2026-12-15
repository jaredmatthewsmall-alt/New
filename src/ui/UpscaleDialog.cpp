// Upscale with AI: right-click a picture or video (media bin or playlist) to make a sharper,
// larger copy with the NPU, the graphics or the processor. The copy is saved next to the
// original and used in its place; the original is kept, and right-click switches back.
#include "ControlWindow.h"

#include "Dialogs.h"
#include "Style.h"
#include "ai/UpscaleJobs.h"
#include "ai/Upscaler.h"
#include "ai/VideoUpscale.h"
#include "core/I18n.h"
#include "core/StageTimer.h"
#include "core/Store.h"
#include "output/ScreenManager.h"
#include "render/SlideRenderer.h"
#include "render/MediaLayer.h"

#include <QButtonGroup>
#include <QCheckBox>
#include <QComboBox>
#include <QDialog>
#include <QDir>
#include <QFileInfo>
#include <QGridLayout>
#include <QGroupBox>
#include <QMenu>
#include <QMessageBox>
#include <QHBoxLayout>
#include <QImageReader>
#include <QLabel>
#include <QProgressBar>
#include <QPushButton>
#include <QRadioButton>
#include <QScrollArea>
#include <QTimer>
#include <QVBoxLayout>

using I18n::t;

namespace {

QString sizeName(QSize s) {
    const int h = std::min(s.width(), s.height());
    if (h >= 2160) return "4K";
    if (h >= 1440) return "1440p";
    if (h >= 1080) return "1080p";
    if (h >= 720) return "720p";
    return QString("%1×%2").arg(s.width()).arg(s.height());
}

// Where the copy goes: next to the original, or in Pillar's own folder when that can't be written
QString outputPath(const QString &src, QSize target, bool video) {
    QFileInfo fi(src);
    QString dir = fi.absolutePath();
    if (!QFileInfo(dir).isWritable()) {
        dir = QDir(Store::dataDir()).filePath("Upscaled media");
        QDir().mkpath(dir);
    }
    QString ext = fi.suffix().toLower();
    if (video) ext = "mp4";
    else if (!QStringList({"png", "jpg", "jpeg", "webp", "bmp", "tif", "tiff"}).contains(ext)) ext = "png";
    const QString base = fi.completeBaseName() + " (" + sizeName(target) + ")";
    QString p = QDir(dir).filePath(base + "." + ext);
    for (int n = 2; QFileInfo::exists(p) || QFileInfo::exists(QDir(dir).filePath(QFileInfo(p).completeBaseName() + ".mkv")); ++n)
        p = QDir(dir).filePath(base + QString(" %1.").arg(n) + ext);
    return p;
}

QString duration(qint64 ms) {
    const qint64 s = ms / 1000;
    return s >= 3600 ? QString("%1:%2:%3").arg(s / 3600).arg(s / 60 % 60, 2, 10, QChar('0')).arg(s % 60, 2, 10, QChar('0'))
                     : QString("%1:%2").arg(s / 60).arg(s % 60, 2, 10, QChar('0'));
}

}  // namespace

UpscaleJobs *ControlWindow::upscaler() {
    if (!upscaleJobs_) {
        Upscale::setCacheDir(QDir(Store::dataDir()).filePath("ai-cache"));
        upscaleJobs_ = new UpscaleJobs(this);
        connect(upscaleJobs_, &UpscaleJobs::finished, this, &ControlWindow::upscaleFinished);
    }
    return upscaleJobs_;
}

// The copy is done: use it wherever the original is used (media bin and playlists)
void ControlWindow::upscaleFinished(const QString &id) {
    const UpscaleState s = upscaler()->job(id);
    if (s.status == UpscaleState::Done) {
        const QString src = s.job.source;
        const bool use = upscaleUse_.value(id, true);
        if (use) {
            for (auto &f : pj::arr(st(), "media"))
                for (auto &m : pj::arr(f, "files"))
                    if (pj::str(m, "path") == src) {
                        m["originalPath"] = ss(src);
                        m["upscaledPath"] = ss(s.result);
                        m["path"] = ss(s.result);
                    }
            for (auto &pl : pj::arr(st(), "playlists"))
                for (auto &it : pj::arr(pl, "items"))
                    if (pj::str(it, "type") == "media" && pj::str(it, "path") == src) it["path"] = ss(s.result);
            saveSoon();
            renderMedia();
            renderItems();
        }
        Style::toast(this, t("Upscaled") + QString::fromUtf8(" “") + s.job.name + QString::fromUtf8("” · ") + t(Upscale::kind(s.device.section(" · ", 0, 0))) + " · " + duration(s.elapsedMs));
    } else if (s.status == UpscaleState::Failed) {
        Style::toast(this, t("Upscaling failed") + QString::fromUtf8(" “") + s.job.name + QString::fromUtf8("”: ") + t(s.detail));
    }
    upscaleUse_.remove(id);
}

void ControlWindow::upscaleMedia(const QString &path, bool video, const QString &name) {
    QString why;
    if (!Upscale::available(&why) || (video && !VideoUpscale::available(&why))) {
        QMessageBox::information(this, t("Upscale with AI"), t(why));
        return;
    }
    if (!QFileInfo::exists(path)) {
        toast(QString::fromUtf8("Can't find the file: ") + path);
        return;
    }
    QSize size;
    QString facts;
    VideoUpscale::Info vinfo;
    if (video) {
        vinfo = VideoUpscale::probe(path);
        if (!vinfo.ok) { QMessageBox::information(this, t("Upscale with AI"), t(vinfo.error)); return; }
        size = vinfo.size;
        facts = t("Video") + QString(" · %1×%2 · %3 · %4 fps").arg(size.width()).arg(size.height()).arg(duration(qint64(vinfo.seconds * 1000))).arg(vinfo.fps, 0, 'f', vinfo.fps == std::floor(vinfo.fps) ? 0 : 2) +
                (vinfo.audio ? QString::fromUtf8(" · ") + t("sound kept") : QString());
    } else {
        QImageReader r(path);
        r.setAutoTransform(true);
        size = r.size();
        if (r.transformation() & QImageIOHandler::TransformationRotate90) size.transpose();
        facts = t("Picture") + QString(" · %1×%2").arg(size.width()).arg(size.height());
    }
    if (size.isEmpty()) { toast("Can't read the picture"); return; }

    QDialog d(this);
    d.setWindowTitle(t("Upscale with AI"));
    d.resize(640, 0);
    auto *v = new QVBoxLayout(&d);
    auto *top = new QHBoxLayout;
    auto *thumb = new QLabel(&d);
    const QImage pic = video ? VideoThumbs::instance().get(path) : SlideRenderer::loadImage(path);
    thumb->setPixmap(QPixmap::fromImage(pic.scaled(200, 112, Qt::KeepAspectRatio, Qt::SmoothTransformation)));
    thumb->setFixedSize(200, 112);
    thumb->setAlignment(Qt::AlignCenter);
    thumb->setStyleSheet("background:#0c0d10; border-radius:6px;");
    auto *info = new QVBoxLayout;
    auto *h2 = new QLabel(name, &d);
    h2->setStyleSheet("font-size:13pt; font-weight:700;");
    h2->setWordWrap(true);
    auto *factsL = new QLabel(facts, &d);
    factsL->setProperty("hint", true);
    info->addWidget(h2);
    info->addWidget(factsL);
    info->addStretch(1);
    top->addWidget(thumb);
    top->addLayout(info, 1);
    v->addLayout(top);

    // sizes: fit the projector, ×2, ×4
    const QSize proj = screens_->mainAudienceSize().isEmpty() ? QSize(1920, 1080) : screens_->mainAudienceSize();
    const double fit = std::clamp(std::max(double(proj.width()) / size.width(), double(proj.height()) / size.height()), 1.0, 4.0);
    auto sized = [&](double f) { return QSize(int(std::lround(size.width() * f)) & (video ? ~1 : ~0), int(std::lround(size.height() * f)) & (video ? ~1 : ~0)); };
    struct Opt { QString label; double f; };
    QList<Opt> opts = {{t("Fit the projector") + QString(" (%1×%2)").arg(proj.width()).arg(proj.height()), fit}, {QString::fromUtf8("2×"), 2.0}, {QString::fromUtf8("4×"), 4.0}};
    auto *sizeBox = new QGroupBox(t("New size"), &d);
    auto *sg = new QVBoxLayout(sizeBox);
    auto *group = new QButtonGroup(&d);
    for (int i = 0; i < opts.size(); ++i) {
        const QSize s = sized(opts[i].f);
        auto *rb = new QRadioButton(opts[i].label + QString::fromUtf8("  →  %1×%2").arg(s.width()).arg(s.height()), sizeBox);
        rb->setEnabled(opts[i].f > 1.01);
        group->addButton(rb, i);
        sg->addWidget(rb);
    }
    if (fit > 1.01) group->button(0)->setChecked(true);
    else group->button(1)->setChecked(true);
    if (fit <= 1.01) {
        auto *note = new QLabel(t("This is already as large as your projector. Upscaling can still make it sharper, but the projector won't show more detail."), sizeBox);
        note->setProperty("hint", true);
        note->setWordWrap(true);
        sg->addWidget(note);
    }
    v->addWidget(sizeBox);

    // which chip
    auto *devRow = new QHBoxLayout;
    auto *dev = new QComboBox(&d);
    dev->setObjectName("upscaleDevice");
    const auto devs = Upscale::devices();
    dev->addItem(t("Automatic") + (devs.isEmpty() ? QString() : QString(" (%1)").arg(t(Upscale::kind(devs.first().id)))), "AUTO");
    for (const auto &x : devs) dev->addItem(t(Upscale::kind(x.id)) + QString::fromUtf8(" — ") + x.label, x.id);
    dev->setCurrentIndex(std::max(0, dev->findData(pj::str(pj::at(S(), "upscale"), "device", "AUTO"))));
    devRow->addWidget(new QLabel(t("Run on"), &d));
    devRow->addWidget(dev, 1);
    v->addLayout(devRow);
    auto *devHint = new QLabel(t("The NPU leaves the graphics free for the projectors. The graphics are often faster for video. The processor always works, but slowly."), &d);
    devHint->setProperty("hint", true);
    devHint->setWordWrap(true);
    v->addWidget(devHint);
    if (const QString more = Upscale::hint(); !more.isEmpty()) {   // an AMD NPU without AMD's software
        auto *npuHint = new QLabel(t(more), &d);
        npuHint->setProperty("hint", true);
        npuHint->setWordWrap(true);
        v->addWidget(npuHint);
    }

    auto *use = new QCheckBox(t("Use the new copy in Pillar when it's done (the original is kept)"), &d);
    use->setChecked(true);
    v->addWidget(use);
    auto *where = new QLabel(&d);
    where->setProperty("hint", true);
    where->setWordWrap(true);
    v->addWidget(where);
    if (video) {
        const qint64 tiles = qint64(std::ceil(size.width() / 224.0) * std::ceil(size.height() / 224.0));
        auto *slow = new QLabel(t(QString("Every frame is enlarged: %1 frames, %2 pieces each. This can take a long time; it runs in the background and Pillar stays usable.").arg(vinfo.frames).arg(tiles)), &d);
        slow->setWordWrap(true);
        slow->setStyleSheet("color:#e5a50a;");
        v->addWidget(slow);
    }
    auto paintWhere = [&] {
        const QSize s = sized(opts[std::max(0, group->checkedId())].f);
        where->setText(t("Saved as") + " " + QDir::toNativeSeparators(outputPath(path, s, video)));
    };
    connect(group, &QButtonGroup::idClicked, &d, paintWhere);
    paintWhere();

    auto *bottom = new QHBoxLayout;
    auto *cancel = Style::button(t("Cancel"), QString(), &d);
    auto *go = Style::button(t("Upscale"), QString(), &d, true);
    bottom->addStretch(1);
    bottom->addWidget(cancel);
    bottom->addWidget(go);
    v->addLayout(bottom);
    connect(cancel, &QPushButton::clicked, &d, &QDialog::reject);
    connect(go, &QPushButton::clicked, &d, &QDialog::accept);
    if (d.exec() != QDialog::Accepted) return;

    pj::obj(S(), "upscale")["device"] = ss(dev->currentData().toString());
    saveSoon();
    UpscaleJob job;
    job.video = video;
    job.source = path;
    job.target = sized(opts[std::max(0, group->checkedId())].f);
    job.output = outputPath(path, job.target, video);
    job.device = dev->currentData().toString();
    job.name = name;
    const QString id = upscaler()->add(job);
    upscaleUse_[id] = use->isChecked();
    showUpscaleJobs();
}

void ControlWindow::showUpscaleJobs() {
    if (upscaleWin_) {
        upscaleWin_->show();
        upscaleWin_->raise();
        return;
    }
    auto *w = new QDialog(this, Qt::Tool);
    upscaleWin_ = w;
    w->setAttribute(Qt::WA_DeleteOnClose);
    w->setWindowTitle(t("Upscaling"));
    w->resize(540, 380);
    auto *v = new QVBoxLayout(w);
    auto *list = new QWidget(w);
    auto *lv = new QVBoxLayout(list);
    lv->setContentsMargins(0, 0, 0, 0);
    auto *scroll = new QScrollArea(w);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(list);
    v->addWidget(scroll, 1);
    auto *row = new QHBoxLayout;
    auto *clear = Style::button(t("Clear finished"), QString(), w);
    auto *close = Style::button(t("Hide"), t("Upscaling carries on in the background"), w, true);
    row->addWidget(clear);
    row->addStretch(1);
    row->addWidget(close);
    v->addLayout(row);

    struct RowW { QLabel *title, *detail; QProgressBar *bar; QPushButton *stop; };
    auto rows = std::make_shared<QHash<QString, RowW>>();
    auto paint = [this, w, list, lv, rows] {
        const auto jobs = upscaler()->jobs();
        for (const auto &s : jobs) {
            if (!rows->contains(s.job.id)) {
                auto *box = new QFrame(list);
                box->setObjectName("upJob");
                box->setStyleSheet("#upJob { border:1px solid #30353d; border-radius:6px; }");
                auto *g = new QGridLayout(box);
                RowW r{new QLabel(box), new QLabel(box), new QProgressBar(box), Style::button(t("Cancel"), QString(), box)};
                r.title->setStyleSheet("font-weight:600;");
                r.detail->setProperty("hint", true);
                r.detail->setWordWrap(true);
                r.bar->setRange(0, 1000);
                r.bar->setTextVisible(false);
                r.bar->setFixedHeight(6);
                g->addWidget(r.title, 0, 0);
                g->addWidget(r.stop, 0, 1, 2, 1);
                g->addWidget(r.bar, 1, 0);
                g->addWidget(r.detail, 2, 0, 1, 2);
                const QString id = s.job.id;
                connect(r.stop, &QPushButton::clicked, w, [this, id] { upscaler()->cancel(id); });
                lv->insertWidget(0, box);
                rows->insert(id, r);
            }
            const RowW &r = (*rows)[s.job.id];
            const QString target = QString("%1×%2").arg(s.job.target.width()).arg(s.job.target.height());
            r.title->setText(s.job.name + QString::fromUtf8("  →  ") + target);
            r.bar->setValue(int(s.progress * 1000));
            r.stop->setVisible(s.status < UpscaleState::Done);
            QString text;
            switch (s.status) {
            case UpscaleState::Queued: text = t("Waiting"); break;
            case UpscaleState::Preparing: text = t(s.detail); break;
            case UpscaleState::Running: {
                text = t(Upscale::kind(s.device.section(" · ", 0, 0))) + QString::fromUtf8(" · ") + s.device.section(" · ", 1) + QString::fromUtf8(" · %1%").arg(int(s.progress * 100));
                if (!s.detail.isEmpty()) text += QString::fromUtf8(" · ") + t("frame") + " " + s.detail;
                if (s.progress > 0.02 && s.elapsedMs > 3000)
                    text += QString::fromUtf8(" · ") + t("about %1 left").arg(duration(qint64(s.elapsedMs * (1 - s.progress) / s.progress)));
                break;
            }
            case UpscaleState::Done:
                text = t("Done") + QString::fromUtf8(" · ") + duration(s.elapsedMs) + QString::fromUtf8(" · ") + t(Upscale::kind(s.device.section(" · ", 0, 0))) +
                       (s.encoder.isEmpty() ? QString() : QString::fromUtf8(" · ") + s.encoder) + "\n" + QDir::toNativeSeparators(s.result);
                break;
            case UpscaleState::Failed: text = t("Failed") + ": " + t(s.detail); break;
            case UpscaleState::Cancelled: text = t("Cancelled"); break;
            }
            r.detail->setText(text);
            r.detail->setStyleSheet(s.status == UpscaleState::Failed ? "color:#e5534b;" : s.status == UpscaleState::Done ? "color:#3fb950;" : QString());
        }
        for (auto it = rows->begin(); it != rows->end();) {   // cleared jobs
            bool still = false;
            for (const auto &s : jobs) still = still || s.job.id == it.key();
            if (!still) {
                it->title->parentWidget()->deleteLater();
                it = rows->erase(it);
            } else {
                ++it;
            }
        }
    };
    connect(upscaler(), &UpscaleJobs::changed, w, paint);
    connect(clear, &QPushButton::clicked, w, [this] { upscaler()->clearFinished(); });
    connect(close, &QPushButton::clicked, w, &QWidget::hide);
    lv->addStretch(1);
    paint();
    w->show();
}

// Right-click entries for a media file: upscale, or switch between the copy and the original
void ControlWindow::addUpscaleActions(QMenu &menu, const QString &fileId) {
    Json *m = findMediaFile(fileId);
    if (!m) return;
    const bool video = pj::str(*m, "type") == "video";
    menu.addAction(QString::fromUtf8("✨  ") + t("Upscale with AI…"), this, [this, fileId, video] {
        if (Json *m2 = findMediaFile(fileId)) upscaleMedia(pj::str(*m2, "path"), video, pj::str(*m2, "name"));
    });
    const QString orig = pj::str(*m, "originalPath"), copy = pj::str(*m, "upscaledPath");
    if (!orig.isEmpty() && !copy.isEmpty()) {
        const bool usingCopy = pj::str(*m, "path") == copy;
        menu.addAction(usingCopy ? QString::fromUtf8("↺  ") + t("Use the original") : QString::fromUtf8("✨  ") + t("Use the upscaled copy"), this, [this, fileId] {
            Json *m2 = findMediaFile(fileId);
            if (!m2) return;
            const QString from = pj::str(*m2, "path");
            const QString to = from == pj::str(*m2, "upscaledPath") ? pj::str(*m2, "originalPath") : pj::str(*m2, "upscaledPath");
            if (!QFileInfo::exists(to)) { toast(QString::fromUtf8("Can't find the file: ") + to); return; }
            (*m2)["path"] = ss(to);
            for (auto &pl : pj::arr(st(), "playlists"))
                for (auto &it : pj::arr(pl, "items"))
                    if (pj::str(it, "type") == "media" && pj::str(it, "path") == from) it["path"] = ss(to);
            saveSoon();
            renderMedia();
            renderItems();
        });
    }
}
