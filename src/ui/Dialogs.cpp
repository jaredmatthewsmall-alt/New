// Song, text and slide editors, plus the Settings, Remote and Clear groups dialogs.
#include "Dialogs.h"
#include <QToolButton>

#include "ControlWindow.h"
#include "Style.h"
#include "core/I18n.h"
#include "core/Slides.h"
#include "core/Store.h"
#include "remote/RemoteServer.h"
#include "render/gpu/Gpu.h"

#include <QCheckBox>
#include <QColorDialog>
#include <QComboBox>
#include <QDialog>
#include <QFileDialog>
#include <QFormLayout>
#include <QGridLayout>
#include <QHBoxLayout>
#include <QKeyEvent>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QRandomGenerator>
#include <QScrollArea>
#include <QShortcut>
#include <QSlider>
#include <QPixmap>
#include <QTimer>
#include <QSpinBox>
#include <QStandardItemModel>
#include <QStyle>
#include <QVBoxLayout>

using I18n::t;

namespace {

QLabel *heading(const QString &s, QWidget *p) {
    auto *l = new QLabel(s, p);
    l->setStyleSheet("font-size:14pt; font-weight:700;");
    return l;
}
QLabel *hint(const QString &s, QWidget *p) {
    auto *l = new QLabel(s, p);
    l->setProperty("hint", true);
    l->setWordWrap(true);
    return l;
}
QLabel *sub(const QString &s, QWidget *p) {
    auto *l = new QLabel(s.toUpper(), p);
    l->setProperty("sublabel", true);
    return l;
}
void ctrlEnter(QDialog *d, QPushButton *save) {
    auto *sc = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Return), d);
    QObject::connect(sc, &QShortcut::activated, save, &QPushButton::click);
    auto *sc2 = new QShortcut(QKeySequence(Qt::CTRL | Qt::Key_Enter), d);
    QObject::connect(sc2, &QShortcut::activated, save, &QPushButton::click);
}
QFont monoish() {
    QFont f;
    f.setFamilies({"Segoe UI", "Malgun Gothic", "Yu Gothic UI", "Noto Sans CJK KR", "Noto Sans"});
    f.setPointSizeF(11);
    return f;
}

}  // namespace

namespace Dialogs {

bool ask(QWidget *parent, const QString &english) {
    QMessageBox box(QMessageBox::Question, "Pillar", t(english), QMessageBox::NoButton, parent);
    QPushButton *yes = box.addButton(t("Yes"), QMessageBox::YesRole);
    box.addButton(t("No"), QMessageBox::NoRole);
    box.setDefaultButton(yes);
    box.exec();
    return box.clickedButton() == yes;
}

SongResult editSong(QWidget *parent, const Json &song, bool isNew) {
    SongResult r;
    QDialog d(parent);
    d.setWindowTitle(t("Song"));
    d.resize(720, 720);
    auto *v = new QVBoxLayout(&d);
    v->addWidget(heading(t("Song"), &d));
    auto *g = new QGridLayout;
    auto *title = new QLineEdit(pj::str(song, "title"), &d);
    title->setPlaceholderText(t("Title"));
    auto *author = new QLineEdit(pj::str(song, "author"), &d);
    author->setPlaceholderText(t("Author (optional)"));
    auto *copy = new QLineEdit(pj::str(song, "copyright"), &d);
    copy->setPlaceholderText(t("Copyright, e.g. 2003 sixsteps Music (optional)"));
    auto *ccli = new QLineEdit(pj::str(song, "ccli"), &d);
    ccli->setPlaceholderText(t("CCLI Song # (optional)"));
    g->addWidget(title, 0, 0);
    g->addWidget(author, 0, 1);
    g->addWidget(copy, 1, 0);
    g->addWidget(ccli, 1, 1);
    v->addLayout(g);
    auto *arrRow = new QHBoxLayout;
    auto *arr = new QLineEdit(pj::str(song, "arrangement"), &d);
    arr->setPlaceholderText(t("Arrangement (optional): V1, C, V2, C, B, C"));
    arr->setToolTip(t("The order the groups are sung. Use group names or short forms: V1 C V2 B PC T"));
    auto *arrHint = hint(QString(), &d);
    arrRow->addWidget(arr, 2);
    arrRow->addWidget(arrHint, 1);
    v->addLayout(arrRow);
    auto *lyrics = new QPlainTextEdit(pj::str(song, "lyrics"), &d);
    lyrics->setFont(monoish());
    lyrics->setPlaceholderText(t(QString::fromUtf8("[Verse 1]\nAmazing grace, how sweet the sound\nThat saved a wretch like me\n\n[Chorus]\n…\n\nBlank line = new slide. A line like [Chorus] or Verse 2: labels the slide.")));
    v->addWidget(lyrics, 1);
    auto paintHint = [&] {
        QStringList groups = Slides::groupLabels(lyrics->toPlainText());
        groups.removeDuplicates();
        arrHint->setText(groups.isEmpty() ? QString() : t("Groups") + ": " + groups.join(", "));
    };
    paintHint();
    QObject::connect(lyrics, &QPlainTextEdit::textChanged, &d, paintHint);
    auto *row = new QHBoxLayout;
    auto *del = Style::button(t("Delete"), QString(), &d);
    del->setProperty("danger", true);
    del->setVisible(!isNew);
    auto *cancel = Style::button(t("Cancel"), QString(), &d);
    auto *save = Style::button(t("Save"), QString(), &d, true);
    row->addWidget(del);
    row->addStretch(1);
    row->addWidget(hint(t("Ctrl+Enter to save"), &d));
    row->addWidget(cancel);
    row->addWidget(save);
    v->addLayout(row);
    ctrlEnter(&d, save);
    QObject::connect(cancel, &QPushButton::clicked, &d, &QDialog::reject);
    QObject::connect(del, &QPushButton::clicked, &d, [&] {
        if (!ask(&d, QString::fromUtf8("Delete “%1”?").arg(pj::str(song, "title")))) return;
        r.remove = true;
        d.accept();
    });
    QObject::connect(save, &QPushButton::clicked, &d, [&] {
        r.ok = true;
        r.data = {{"title", ss(title->text().trimmed().isEmpty() ? t("Untitled song") : title->text().trimmed())},
                  {"author", ss(author->text().trimmed())},
                  {"lyrics", ss(lyrics->toPlainText())},
                  {"arrangement", ss(arr->text().trimmed())},
                  {"copyright", ss(copy->text().trimmed())},
                  {"ccli", ss(ccli->text().trimmed())}};
        d.accept();
    });
    title->setFocus();
    d.exec();
    return r;
}

TextResult editText(QWidget *parent, const QString &head, const QString &title, const QString &text,
                    const std::vector<std::pair<QString, QString>> &libs, const QString &libId, bool canDelete, const QString &saveLabel) {
    TextResult r;
    QDialog d(parent);
    d.setWindowTitle(head);
    d.resize(700, 640);
    auto *v = new QVBoxLayout(&d);
    v->addWidget(heading(head, &d));
    auto *top = new QHBoxLayout;
    auto *te = new QLineEdit(title, &d);
    te->setPlaceholderText(t("Title, e.g. Sunday sermon or Announcements"));
    top->addWidget(te, 1);
    QComboBox *lib = nullptr;
    if (!libs.empty()) {
        lib = new QComboBox(&d);
        lib->setToolTip(t("Library"));
        for (const auto &[id, name] : libs) lib->addItem(name, id);
        lib->setCurrentIndex(std::max(0, lib->findData(libId)));
        top->addWidget(lib);
    }
    v->addLayout(top);
    auto *body = new QPlainTextEdit(text, &d);
    body->setFont(monoish());
    body->setPlaceholderText(t("Type text here. Leave a blank line to start a new slide.\nLines starting with // are stage-only notes."));
    v->addWidget(body, 1);
    auto *row = new QHBoxLayout;
    auto *cancel = Style::button(t("Cancel"), QString(), &d);
    auto *del = Style::button(t("Delete"), QString(), &d);
    del->setProperty("danger", true);
    del->setVisible(canDelete);
    auto *save = Style::button(saveLabel.isEmpty() ? t("Save") : saveLabel, QString(), &d, true);
    row->addWidget(hint(t("Ctrl+Enter to save"), &d));
    row->addStretch(1);
    row->addWidget(cancel);
    row->addWidget(del);
    row->addWidget(save);
    v->addLayout(row);
    ctrlEnter(&d, save);
    QObject::connect(cancel, &QPushButton::clicked, &d, &QDialog::reject);
    QObject::connect(del, &QPushButton::clicked, &d, [&] {
        if (!ask(&d, QString::fromUtf8("Delete “%1”?").arg(title))) return;
        r.remove = true;
        d.accept();
    });
    QObject::connect(save, &QPushButton::clicked, &d, [&] {
        r.ok = true;
        r.title = te->text().trimmed();
        r.text = body->toPlainText();
        r.libId = lib ? lib->currentData().toString() : libId;
        d.accept();
    });
    te->setFocus();
    d.exec();
    return r;
}

SlideResult editSlide(QWidget *parent, const QString &head, const QString &where, const QString &label, const QString &text,
                      const QString &notes, const std::function<QImage(const QString &, const QString &, QSize)> &preview) {
    SlideResult r;
    QDialog d(parent);
    d.setWindowTitle(head);
    d.resize(preview ? 760 : 600, preview ? 820 : 480);
    auto *v = new QVBoxLayout(&d);
    v->addWidget(heading(head, &d));
    auto *top = new QHBoxLayout;
    auto *le = new QLineEdit(label, &d);
    le->setPlaceholderText(t("Label (optional), e.g. Chorus"));
    top->addWidget(le, 1);
    top->addWidget(hint(where, &d));
    v->addLayout(top);
    // The slide itself, in its theme and background, redrawn as you type
    QLabel *pic = nullptr;
    if (preview) {
        pic = new QLabel(&d);
        pic->setObjectName("slidePreview");
        pic->setAlignment(Qt::AlignCenter);
        pic->setMinimumSize(320, 180);
        pic->setSizePolicy(QSizePolicy::Expanding, QSizePolicy::Preferred);
        pic->setStyleSheet("background:#000;border:1px solid #333;");
        v->addWidget(pic, 4);
    }
    auto *te = new QPlainTextEdit(text, &d);
    te->setFont(monoish());
    te->setPlaceholderText(t("Slide text. Each line shows as its own line."));
    v->addWidget(te, 3);
    QTimer redraw;
    if (pic) {
        redraw.setSingleShot(true);
        redraw.setInterval(120);
        QObject::connect(&redraw, &QTimer::timeout, &d, [&] {
            const int w = std::max(320, pic->width() - 2);
            const QSize sz(w, w * 9 / 16);
            const qreal dpr = pic->devicePixelRatioF();
            QImage img = preview(le->text().trimmed(), te->toPlainText(), (QSizeF(sz) * dpr).toSize());
            if (img.isNull()) return;
            img.setDevicePixelRatio(dpr);
            pic->setMinimumHeight(sz.height() + 2);
            pic->setPixmap(QPixmap::fromImage(img));
        });
        QObject::connect(te, &QPlainTextEdit::textChanged, &redraw, qOverload<>(&QTimer::start));
        QObject::connect(le, &QLineEdit::textChanged, &redraw, qOverload<>(&QTimer::start));
        QTimer::singleShot(0, &d, [&redraw] { redraw.start(0); });
    }
    v->addWidget(sub(t("Stage note (only on the stage display)"), &d));
    auto *ne = new QPlainTextEdit(notes, &d);
    ne->setPlaceholderText(t("e.g. Band: soft, keys only"));
    ne->setMaximumHeight(70);
    v->addWidget(ne, 1);
    auto *row = new QHBoxLayout;
    auto *cancel = Style::button(t("Cancel"), QString(), &d);
    auto *save = Style::button(t("Save"), QString(), &d, true);
    row->addWidget(hint(t("Ctrl+Enter to save"), &d));
    row->addStretch(1);
    row->addWidget(cancel);
    row->addWidget(save);
    v->addLayout(row);
    ctrlEnter(&d, save);
    QObject::connect(cancel, &QPushButton::clicked, &d, &QDialog::reject);
    QObject::connect(save, &QPushButton::clicked, &d, [&] {
        r.ok = true;
        r.label = le->text().trimmed();
        r.text = te->toPlainText();
        r.notes = ne->toPlainText().trimmed();
        d.accept();
    });
    te->setFocus();
    te->moveCursor(QTextCursor::End);
    d.exec();
    return r;
}

}  // namespace Dialogs

// =====================================================================================
// Settings
// =====================================================================================
void ControlWindow::openSettings() {
    QDialog d(this);
    d.setWindowTitle(t("Settings"));
    d.resize(640, 640);
    auto *v = new QVBoxLayout(&d);
    v->addWidget(heading(t("Settings"), &d));
    auto *f = new QFormLayout;
    f->setLabelAlignment(Qt::AlignRight);
    f->setHorizontalSpacing(14);
    v->addLayout(f);
    Json &s = S();
    if (!s["background"].is_object()) s["background"] = Json::object();

    auto *scr = Style::button(t(QString::fromUtf8("Open Screen Configuration…")), QString(), &d, true);
    f->addRow(Style::amp(t("Screens & resolution")), scr);
    connect(scr, &QPushButton::clicked, &d, [this, &d] { d.accept(); QTimer::singleShot(0, this, &ControlWindow::openScreens); });

    auto *c24 = new QCheckBox(t("24-hour clock on stage"), &d);
    c24->setChecked(pj::boolean(s, "clock24"));
    f->addRow(QString(), c24);
    connect(c24, &QCheckBox::toggled, &d, [this](bool on) { S()["clock24"] = on; pushSettings(); });

    auto *onSlide = new QCheckBox(t("Advanced Edit: type and format text boxes on the slide (no side text box)"), &d);
    onSlide->setObjectName("settingsEditOnSlide");
    onSlide->setChecked(pj::boolean(s, "editOnSlide"));
    onSlide->setToolTip(t("Double-click a text box on the slide to type in it; a bar above it sets the font, size, colour, alignment and lists."));
    f->addRow(t("Editing"), onSlide);
    connect(onSlide, &QCheckBox::toggled, &d, [this](bool on) {
        S()["editOnSlide"] = on;
        saveSoon();
    });

    auto *upd = new QCheckBox(t("Check for updates when Pillar starts"), &d);
    upd->setObjectName("settingsAutoUpdate");
    upd->setChecked(pj::boolean(pj::at(s, "updates"), "auto", true));
    auto *updNow = Style::button(t(QString::fromUtf8("Check now…")), QString(), &d);
    auto *updRow = new QHBoxLayout;
    updRow->addWidget(upd);
    updRow->addStretch(1);
    updRow->addWidget(updNow);
    f->addRow(t("Updates"), updRow);
    connect(upd, &QCheckBox::toggled, &d, [this](bool on) {
        Json &u = S()["updates"];
        if (!u.is_object()) u = Json::object();
        u["auto"] = on;
        saveSoon();
    });
    connect(updNow, &QPushButton::clicked, &d, [this] { checkForUpdates(true); });

    auto *theme = Style::button(Style::amp(t(QString::fromUtf8("Open the Shape & Text editor…"))), QString(), &d, true);
    f->addRow(t("Text style"), theme);
    connect(theme, &QPushButton::clicked, &d, [this, &d] { d.accept(); QTimer::singleShot(0, this, [this] { openThemeEditor("default"); }); });

    // the theme each kind of item starts with (one for songs, one for presentations and sermons, one for Bible verses)
    {
        auto *hdr = new QLabel("<b>" + t("Default themes") + "</b>", &d);
        f->addRow(QString(), hdr);
        for (auto [kind, label] : {std::pair{"song", "Songs"}, std::pair{"pres", "Presentations & sermons"}, std::pair{"bible", "Bible verses"}}) {
            QToolButton *b = defaultThemeButton(kind, &d);
            f->addRow(Style::amp(t(label)), b);
        }
        auto *note = new QLabel(t("A song or presentation given its own theme keeps it."), &d);
        note->setProperty("hint", true);
        note->setWordWrap(true);
        f->addRow(QString(), note);
    }

    auto *trans = new QSpinBox(&d);
    trans->setRange(0, 3000);
    trans->setSingleStep(50);
    trans->setSuffix(" ms");
    trans->setValue(int(pj::num(s, "transition", 400)));
    f->addRow(t("Transition (ms)"), trans);
    connect(trans, &QSpinBox::valueChanged, &d, [this](int x) { S()["transition"] = x; pushSettings(); });

    auto *bgType = new QComboBox(&d);
    bgType->addItem(t("Solid colour"), "color");
    bgType->addItem(t("Image"), "image");
    bgType->addItem(t("Video (loops)"), "video");
    bgType->setCurrentIndex(std::max(0, bgType->findData(pj::str(s["background"], "type", "color"))));
    f->addRow(t("Background"), bgType);
    connect(bgType, &QComboBox::activated, &d, [this, bgType] { S()["background"]["type"] = ss(bgType->currentData().toString()); pushSettings(); });

    auto *bgColor = new QPushButton(&d);
    bgColor->setFixedWidth(60);
    auto paintBg = [this, bgColor] { bgColor->setStyleSheet("background:" + pj::str(S()["background"], "color", "#000000") + "; border:1px solid #555; min-height:20px;"); };
    paintBg();
    f->addRow(t("Background colour"), bgColor);
    connect(bgColor, &QPushButton::clicked, &d, [this, &d, paintBg] {
        QColor c = QColorDialog::getColor(QColor(pj::str(S()["background"], "color", "#000000")), &d);
        if (!c.isValid()) return;
        S()["background"]["color"] = ss(c.name());
        paintBg();
        pushSettings();
    });

    auto *bgRow = new QHBoxLayout;
    auto *bgFile = new QLineEdit(pj::str(s["background"], "file"), &d);
    bgFile->setReadOnly(true);
    bgFile->setPlaceholderText(t("none"));
    auto *bgPick = Style::button(t(QString::fromUtf8("Browse…")), QString(), &d);
    bgRow->addWidget(bgFile, 1);
    bgRow->addWidget(bgPick);
    f->addRow(t("Background file"), bgRow);
    connect(bgPick, &QPushButton::clicked, &d, [this, &d, bgFile, bgType] {
        const QString fn = QFileDialog::getOpenFileName(&d, t("Background file"), QString(),
                                                        t("Pictures and videos") + " (*.png *.jpg *.jpeg *.gif *.bmp *.webp *.mp4 *.webm *.mov *.m4v *.avi *.mkv)");
        if (fn.isEmpty()) return;
        S()["background"]["file"] = ss(fn);
        S()["background"]["type"] = isVideoPath(fn) ? "video" : "image";
        bgFile->setText(fn);
        bgType->setCurrentIndex(std::max(0, bgType->findData(isVideoPath(fn) ? "video" : "image")));
        pushSettings();
    });

    auto *dim = new QSlider(Qt::Horizontal, &d);
    dim->setRange(0, 90);
    dim->setSingleStep(5);
    dim->setValue(int(std::round(pj::num(s["background"], "dim", 0) * 100)));
    f->addRow(t("Darken background"), dim);
    connect(dim, &QSlider::valueChanged, &d, [this](int x) { S()["background"]["dim"] = x / 100.0; pushSettings(); });

    auto *logoKind = new QComboBox(&d);
    logoKind->addItem(t("A picture or video file"), "file");
    logoKind->addItem(t("A slide (e.g. a church logo slide)"), "slide");
    logoKind->setCurrentIndex(pj::str(s, "logoKind") == "slide" ? 1 : 0);
    f->addRow(t("Logo button shows"), logoKind);

    auto *logoFileW = new QWidget(&d);
    auto *lr = new QHBoxLayout(logoFileW);
    lr->setContentsMargins(0, 0, 0, 0);
    auto *logoFile = new QLineEdit(pj::str(s, "logo"), logoFileW);
    logoFile->setReadOnly(true);
    logoFile->setPlaceholderText(t("none"));
    auto *logoPick = Style::button(t(QString::fromUtf8("Browse…")), QString(), logoFileW);
    lr->addWidget(logoFile, 1);
    lr->addWidget(logoPick);
    f->addRow(t("Logo file"), logoFileW);
    connect(logoPick, &QPushButton::clicked, &d, [this, &d, logoFile] {
        const QString fn = QFileDialog::getOpenFileName(&d, t("Logo file"), QString(),
                                                        t("Pictures and videos") + " (*.png *.jpg *.jpeg *.gif *.bmp *.webp *.mp4 *.webm *.mov *.m4v)");
        if (fn.isEmpty()) return;
        S()["logo"] = ss(fn);
        logoFile->setText(fn);
        saveSoon();
    });

    auto *logoSlide = new QComboBox(&d);
    logoSlide->setMaxVisibleItems(20);
    logoSlide->addItem(t(QString::fromUtf8("Choose a slide…")), QString());
    auto addGroup = [&](const QString &label, const char *kind, const Json &obj, const std::vector<Slide> &slides) {
        logoSlide->addItem(label, QString());
        auto *model = qobject_cast<QStandardItemModel *>(logoSlide->model());
        if (model) model->item(logoSlide->count() - 1)->setEnabled(false);
        for (int i = 0; i < int(slides.size()); ++i) {
            const Slide &sl = slides[i];
            QString cap = !sl.label.isEmpty() ? sl.label : sl.hasMedia() ? pj::str(sl.media, "name") : sl.text.section('\n', 0, 0);
            cap = cap.left(50);
            if (cap.isEmpty()) cap = t("Slide");
            logoSlide->addItem(QString("    %1. %2").arg(i + 1).arg(cap), QString("%1:%2:%3").arg(kind, pj::str(obj, "id")).arg(i));
        }
    };
    for (const auto &p : pj::at(st(), "presentations"))
        addGroup(libName(pj::str(p, "libId")) + QString::fromUtf8(" ▸ ") + pj::str(p, "title"), "pres", p, Slides::parse(pj::str(p, "text")));
    for (const auto &sg : pj::at(st(), "songs"))
        addGroup(QString::fromUtf8("♪ ") + pj::str(sg, "title"), "song", sg, Slides::parse(pj::str(sg, "lyrics")));
    logoSlide->setCurrentIndex(std::max(0, logoSlide->findData(pj::str(s, "logoSlide"))));
    f->addRow(t("Logo slide"), logoSlide);
    connect(logoSlide, &QComboBox::activated, &d, [this, logoSlide] { S()["logoSlide"] = ss(logoSlide->currentData().toString()); pushSettings(); });
    auto showLogoRows = [f, logoFileW, logoSlide, logoKind] {
        const bool slide = logoKind->currentData().toString() == "slide";
        f->setRowVisible(logoFileW, !slide);
        f->setRowVisible(logoSlide, slide);
    };
    showLogoRows();
    connect(logoKind, &QComboBox::activated, &d, [this, logoKind, showLogoRows] {
        S()["logoKind"] = ss(logoKind->currentData().toString());
        showLogoRows();
        pushSettings();
    });

    auto *ccliShow = new QComboBox(&d);
    ccliShow->addItem(t("On the first slide"), "first");
    ccliShow->addItem(t("On the last slide"), "last");
    ccliShow->addItem(t("On every slide"), "all");
    ccliShow->addItem(t("Don't show"), "none");
    ccliShow->setCurrentIndex(std::max(0, ccliShow->findData(pj::str(s, "ccliShow", "first"))));
    f->addRow(t("Song copyright (CCLI) line"), ccliShow);
    connect(ccliShow, &QComboBox::activated, &d, [this, ccliShow] {
        S()["ccliShow"] = ss(ccliShow->currentData().toString());
        pushSettings();
        if (hasCur()) rebuildCur();
    });
    auto *lic = new QLineEdit(pj::str(s, "ccliLicense"), &d);
    lic->setPlaceholderText(t("e.g. 1234567"));
    f->addRow(t("CCLI License #"), lic);
    connect(lic, &QLineEdit::textEdited, &d, [this](const QString &x) {
        S()["ccliLicense"] = ss(x.trimmed());
        pushSettings();
    });

    // Hardware acceleration: the graphics API is picked once at start-up, so a change waits for a restart
    auto *gpu = new QCheckBox(t("Use the graphics card (GPU) for the live output"), &d);
    gpu->setChecked(Gpu::available() && pj::boolean(Store::readPrefs(), "gpu", true));
    gpu->setEnabled(Gpu::available());
    f->addRow(t("Hardware acceleration"), gpu);
    auto *gpuInfo = hint(Gpu::available() ? t("Now:") + " " + Gpu::describe() + "\n" + t("A change applies the next time Pillar starts.")
                                          : t("This copy of Pillar was built without GPU drawing."), &d);
    gpuInfo->setWordWrap(true);
    f->addRow(QString(), gpuInfo);
    connect(gpu, &QCheckBox::toggled, &d, [](bool on) {
        Json prefs = Store::readPrefs();
        prefs["gpu"] = on;
        Store::writePrefs(prefs);
    });

    v->addStretch(1);
    auto *row = new QHBoxLayout;
    row->addWidget(hint(t("Changes apply live."), &d));
    row->addStretch(1);
    auto *done = Style::button(t("Done"), QString(), &d, true);
    row->addWidget(done);
    v->addLayout(row);
    connect(done, &QPushButton::clicked, &d, &QDialog::accept);
    d.exec();
    saveSoon();
    if (hasCur()) rebuildCur();
}

// =====================================================================================
// Remote
// =====================================================================================
void ControlWindow::openRemote() {
    QDialog d(this);
    d.setWindowTitle(t("Pillar Remote"));
    d.resize(560, 520);
    auto *v = new QVBoxLayout(&d);
    v->addWidget(heading(t("Pillar Remote"), &d));
    v->addWidget(hint(t("Change slides, go to Bible passages, play media, run macros and timers, and send stage messages from a phone with the PillarRemote app."), &d));
    auto *on = new QCheckBox(t("Allow phones to control Pillar"), &d);
    on->setStyleSheet("font-size:11pt; font-weight:600;");
    on->setChecked(pj::boolean(remoteCfg(), "enabled"));
    v->addWidget(on);
    auto *status = hint(QString(), &d);
    v->addWidget(status);
    auto *details = new QWidget(&d);
    auto *dv = new QVBoxLayout(details);
    dv->setContentsMargins(0, 0, 0, 0);
    auto *grid = new QGridLayout;
    auto *pinBox = new QVBoxLayout;
    pinBox->addWidget(sub("PIN", details));
    auto *pin = new QLabel(details);
    pin->setStyleSheet("font-size:28pt; font-weight:800; letter-spacing:6px; color:#fdc906;");
    pin->setTextInteractionFlags(Qt::TextSelectableByMouse);
    pinBox->addWidget(pin);
    auto *newPin = Style::button(t("New PIN"), QString(), details);
    pinBox->addWidget(newPin, 0, Qt::AlignLeft);
    pinBox->addStretch(1);
    auto *info = new QVBoxLayout;
    info->addWidget(sub(t("Computer"), details));
    auto *name = new QLabel(details);
    info->addWidget(name);
    info->addWidget(sub(t("Address"), details));
    auto *addr = new QLabel(details);
    addr->setTextInteractionFlags(Qt::TextSelectableByMouse);
    info->addWidget(addr);
    info->addWidget(sub(t("Port"), details));
    auto *port = new QSpinBox(details);
    port->setRange(1024, 65535);
    port->setValue(pj::integer(remoteCfg(), "port", 1789));
    port->setFixedWidth(110);
    info->addWidget(port);
    grid->addLayout(pinBox, 0, 0);
    grid->addLayout(info, 0, 1);
    grid->setColumnStretch(1, 1);
    dv->addLayout(grid);
    auto *steps = new QLabel(QString("<ol><li>%1</li><li>%2</li><li>%3</li></ol>")
                                 .arg(t("Connect the phone to the same Wi-Fi as this computer."),
                                      t("Open PillarRemote and tap <b>Find</b>, or type the address above."), t("Enter the PIN.")),
                             details);
    steps->setWordWrap(true);
    dv->addWidget(steps);
    dv->addWidget(hint(t("If Windows asks about the firewall, tick <b>Private networks</b> and click <b>Allow</b>. If the phone can't find Pillar, check that the Wi-Fi network is set to Private in Windows."), details));
    v->addWidget(details);
    v->addStretch(1);
    auto *row = new QHBoxLayout;
    row->addStretch(1);
    auto *done = Style::button(t("Done"), QString(), &d, true);
    row->addWidget(done);
    v->addLayout(row);

    auto paint = [&, this] {
        const Json info2 = remote_->info();
        const bool isOn = pj::boolean(info2, "on");
        pin->setText(pj::str(remoteCfg(), "pin"));
        const QString err = pj::str(info2, "error");
        status->setProperty("bad", !err.isEmpty());
        status->setProperty("good", err.isEmpty() && isOn);
        status->style()->unpolish(status);
        status->style()->polish(status);
        const int clients = pj::integer(info2, "clients");
        if (!err.isEmpty()) status->setText(err);
        else if (isOn) status->setText(clients ? t(QString("On · %1 phone%2 connected").arg(clients).arg(clients == 1 ? "" : "s")) : t(QString::fromUtf8("On · waiting for a phone")));
        else status->setText(t("Off"));
        QStringList a;
        for (const auto &x : pj::at(info2, "addresses"))
            a << QString("<b>%1:%2</b> <span style='color:#8d939c'>%3</span>").arg(pj::str(x, "address").toHtmlEscaped()).arg(pj::integer(info2, "port")).arg(pj::str(x, "name").toHtmlEscaped());
        addr->setText(a.isEmpty() ? t("No network found. Connect this computer to Wi-Fi.") : a.join("<br>"));
        name->setText(pj::str(info2, "name"));
        details->setVisible(isOn);
    };
    paint();
    auto conn = connect(remote_, &RemoteServer::changed, &d, paint);
    connect(on, &QCheckBox::toggled, &d, [&, this](bool x) {
        remoteCfg()["enabled"] = x;
        saveSoon();
        applyRemote();
        paint();
    });
    connect(port, &QSpinBox::editingFinished, &d, [&, this] {
        if (port->value() == pj::integer(remoteCfg(), "port")) return;
        remoteCfg()["port"] = port->value();
        saveSoon();
        applyRemote();
        paint();
    });
    connect(newPin, &QPushButton::clicked, &d, [&, this] {
        remoteCfg()["pin"] = ss(QString::number(QRandomGenerator::global()->bounded(1000, 10000)));
        saveSoon();
        applyRemote();
        paint();
        Style::toast(this, t("New PIN. Enter it on your phones."));
    });
    connect(done, &QPushButton::clicked, &d, &QDialog::accept);
    d.exec();
    disconnect(conn);
}

// =====================================================================================
// Clear groups
// =====================================================================================
void ControlWindow::openClearGroups() {
    static const std::vector<std::pair<QString, const char *>> layers = {{"slide", "Slide text"}, {"media", "Media"}, {"messages", "Messages"}, {"logo", "Logo"}};
    QDialog d(this);
    d.setWindowTitle(t("Clear groups"));
    d.resize(640, 420);
    auto *v = new QVBoxLayout(&d);
    v->addWidget(heading(t("Clear groups"), &d));
    v->addWidget(hint(t(QString::fromUtf8("A clear group clears several things at once. Use it from the buttons under Clear, or right-click a slide or picture ▸ Clear when shown.")), &d));
    auto *box = new QWidget(&d);
    auto *bl = new QVBoxLayout(box);
    bl->setContentsMargins(0, 0, 0, 0);
    auto *scroll = new QScrollArea(&d);
    scroll->setWidgetResizable(true);
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidget(box);
    v->addWidget(scroll, 1);
    auto commit = [this] {
        saveSoon();
        renderClearGroups();
        renderSlides();
    };
    std::function<void()> draw;
    draw = [&, this] {
        while (QLayoutItem *i = bl->takeAt(0)) {
            if (i->widget()) { i->widget()->hide(); i->widget()->deleteLater(); }
            if (i->layout()) {
                while (QLayoutItem *j = i->layout()->takeAt(0)) {
                    if (j->widget()) { j->widget()->hide(); j->widget()->deleteLater(); }
                    delete j;
                }
            }
            delete i;
        }
        Json &G = pj::arr(S(), "clearGroups");
        for (size_t gi = 0; gi < G.size(); ++gi) {
            auto *row = new QHBoxLayout;
            auto *nm = new QLineEdit(pj::str(G[gi], "name"), box);
            connect(nm, &QLineEdit::textEdited, box, [this, gi, commit](const QString &x) {
                Json &G2 = pj::arr(S(), "clearGroups");
                if (gi < G2.size()) G2[gi]["name"] = ss(x);
                commit();
            });
            row->addWidget(nm, 1);
            for (const auto &[k, l] : layers) {
                auto *cb = new QCheckBox(t(l), box);
                bool has = false;
                for (const auto &x : pj::at(G[gi], "layers")) if (pj::toQString(x) == k) has = true;
                cb->setChecked(has);
                const QString key = k;
                connect(cb, &QCheckBox::toggled, box, [this, gi, key, commit](bool on) {
                    Json &G2 = pj::arr(S(), "clearGroups");
                    if (gi >= G2.size()) return;
                    Json now = Json::array();
                    for (const auto &[k2, l2] : layers) {
                        bool h = k2 == key ? on : false;
                        if (k2 != key) for (const auto &x : pj::at(G2[gi], "layers")) if (pj::toQString(x) == k2) h = true;
                        if (h) now.push_back(ss(k2));
                    }
                    G2[gi]["layers"] = now;
                    commit();
                });
                row->addWidget(cb);
            }
            auto *x = Style::iconButton(QString::fromUtf8("✕"), t("Delete"), box);
            connect(x, &QPushButton::clicked, box, [&, gi, commit] {
                Json &G2 = pj::arr(S(), "clearGroups");
                if (gi < G2.size()) G2.erase(G2.begin() + gi);
                commit();
                QTimer::singleShot(0, &d, draw);
            });
            row->addWidget(x);
            bl->addLayout(row);
        }
        if (G.empty()) bl->addWidget(hint(t("No clear groups yet."), box));
        bl->addStretch(1);
    };
    draw();
    auto *row = new QHBoxLayout;
    auto *add = Style::button(QString::fromUtf8("＋ ") + t("New clear group"), QString(), &d);
    auto *done = Style::button(t("Done"), QString(), &d, true);
    row->addWidget(add);
    row->addStretch(1);
    row->addWidget(done);
    v->addLayout(row);
    connect(add, &QPushButton::clicked, &d, [&, commit] {
        pj::arr(S(), "clearGroups").push_back({{"id", uid()}, {"name", ss(t("New clear group"))}, {"layers", Json::array({"media"})}});
        commit();
        draw();
    });
    connect(done, &QPushButton::clicked, &d, &QDialog::accept);
    d.exec();
}
