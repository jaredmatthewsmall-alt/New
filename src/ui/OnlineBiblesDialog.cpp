// Online Bibles: the ESV (Crossway's free key) and the NLT, Amplified and others (API.Bible's free
// Starter plan), read a chapter at a time with the church's own keys (remote/OnlineBibleClient).
#include "ControlWindow.h"

#include "Style.h"
#include "core/I18n.h"
#include "remote/OnlineBibleClient.h"

#include <QCheckBox>
#include <QDialog>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QLabel>
#include <QLineEdit>
#include <QListWidget>
#include <QPointer>
#include <QPushButton>
#include <QVBoxLayout>

using I18n::t;
using OnlineBible::Service;
using OnlineBible::Source;

namespace {

void putSource(QListWidgetItem *li, const Source &s) {
    li->setData(Qt::UserRole, s.apiId);
    li->setData(Qt::UserRole + 1, s.id);
    li->setData(Qt::UserRole + 2, s.name);
    li->setData(Qt::UserRole + 3, s.lang);
    li->setData(Qt::UserRole + 4, s.copyright);
}

Source getSource(const QListWidgetItem *li) {
    Source s;
    s.service = Service::ApiBible;
    s.apiId = li->data(Qt::UserRole).toString();
    s.id = li->data(Qt::UserRole + 1).toString();
    s.name = li->data(Qt::UserRole + 2).toString();
    s.lang = li->data(Qt::UserRole + 3).toString();
    s.copyright = li->data(Qt::UserRole + 4).toString();
    return s;
}

}  // namespace

void ControlWindow::openOnlineBibles() {
    if (onlineDlg_) {
        onlineDlg_->raise();
        onlineDlg_->activateWindow();
        return;
    }
    auto *d = new QDialog(this);
    onlineDlg_ = d;
    d->setAttribute(Qt::WA_DeleteOnClose);
    d->setObjectName("onlineBibles");
    d->setWindowTitle(t("Online Bibles"));
    const OnlineBible::Config cfg = online_->config();
    auto *v = new QVBoxLayout(d);
    auto hint = [d](const QString &html) {
        auto *l = new QLabel(html, d);
        l->setProperty("hint", true);
        l->setWordWrap(true);
        l->setTextFormat(Qt::RichText);
        l->setOpenExternalLinks(true);
        return l;
    };
    auto link = [](const QString &url, const QString &text) { return QString("<a style='color:#8fb4ff' href='%1'>%2</a>").arg(url, text); };
    auto *h2 = new QLabel(t("Online Bibles"), d);
    h2->setStyleSheet("font-size:14pt; font-weight:700;");
    v->addWidget(h2);
    v->addWidget(hint(t("Some translations can't be shipped with Pillar, but their publishers give churches a free key to read them online. "
                        "Pillar reads a chapter at a time while you use it, keeps no more than 500 verses in memory, and saves none of it on this computer.")));

    // ---- ESV -----------------------------------------------------------------------------------
    auto *esvBox = new QGroupBox(t("ESV (English Standard Version) from Crossway"), d);
    auto *ev = new QVBoxLayout(esvBox);
    ev->addWidget(hint(t("Free for churches and personal use. Sign in at %1, choose <b>Create an API application</b> (a name and a sentence about your church is enough), then copy its key here.")
                           .arg(link("https://api.esv.org/account/create-application/", "api.esv.org"))));
    auto *esvRow = new QHBoxLayout;
    auto *esvKey = new QLineEdit(cfg.esvKey, esvBox);
    esvKey->setObjectName("esvKey");
    esvKey->setEchoMode(QLineEdit::Password);
    esvKey->setPlaceholderText(t("ESV key"));
    auto *esvShow = new QCheckBox(t("Show"), esvBox);
    auto *esvTest = Style::button(t("Test key"), QString(), esvBox);
    esvTest->setObjectName("esvTest");
    esvRow->addWidget(esvKey, 1);
    esvRow->addWidget(esvShow);
    esvRow->addWidget(esvTest);
    ev->addLayout(esvRow);
    auto *esvStatus = new QLabel(esvBox);
    esvStatus->setObjectName("esvStatus");
    esvStatus->setWordWrap(true);
    ev->addWidget(esvStatus);
    auto *esvOn = new QCheckBox(t("Show the ESV in the translation list"), esvBox);
    esvOn->setObjectName("esvOn");
    esvOn->setChecked(cfg.esvOn);
    ev->addWidget(esvOn);
    ev->addWidget(hint(t("Crossway's terms: not for selling, every passage marked “ESV” (Pillar puts it after the reference, so keep the reference showing), the key is yours alone, and the ESV text may not be given to AI tools. Read them at %1.")
                           .arg(link("https://api.esv.org/", "api.esv.org"))));
    v->addWidget(esvBox);

    // ---- API.Bible -----------------------------------------------------------------------------
    auto *apiBox = new QGroupBox(t("NLT, Amplified and more from API.Bible"), d);
    auto *av = new QVBoxLayout(apiBox);
    av->addWidget(hint(t("API.Bible (American Bible Society) has the New Living Translation, the Amplified Bible, NASB, The Message, CEV, GNT and many more. "
                         "Its free Starter plan includes up to 3 of these for churches and ministries that don't sell anything. "
                         "Sign up at %1, choose your Bibles under <b>Plan ▸ Edit Bible Licenses</b>, then copy the key from your dashboard here. "
                         "(Tyndale's own NLT service closes on 1 January 2027 and sends people to API.Bible.)")
                           .arg(link("https://api.bible/", "api.bible"))));
    auto *apiRow = new QHBoxLayout;
    auto *apiKey = new QLineEdit(cfg.apiKey, apiBox);
    apiKey->setObjectName("apiBibleKey");
    apiKey->setEchoMode(QLineEdit::Password);
    apiKey->setPlaceholderText(t("API.Bible key"));
    auto *apiShow = new QCheckBox(t("Show"), apiBox);
    auto *apiLoad = Style::button(t("Show my Bibles"), t("Ask API.Bible which Bibles your key gives"), apiBox);
    apiLoad->setObjectName("apiBibleLoad");
    apiRow->addWidget(apiKey, 1);
    apiRow->addWidget(apiShow);
    apiRow->addWidget(apiLoad);
    av->addLayout(apiRow);
    auto *apiStatus = new QLabel(apiBox);
    apiStatus->setObjectName("apiBibleStatus");
    apiStatus->setWordWrap(true);
    av->addWidget(apiStatus);
    auto *filter = new QLineEdit(apiBox);
    filter->setObjectName("apiBibleFilter");
    filter->setPlaceholderText(QString::fromUtf8("🔍 ") + t("Find a Bible (NLT, Amplified, Spanish …)"));
    filter->setClearButtonEnabled(true);
    av->addWidget(filter);
    auto *list = new QListWidget(apiBox);
    list->setObjectName("apiBibleList");
    list->setMinimumHeight(150);
    av->addWidget(list, 1);
    av->addWidget(hint(t("Tick the ones to show in Pillar's translation list. API.Bible's free plan asks that its name and link are shown: Pillar shows them under the verses.")));
    v->addWidget(apiBox, 1);
    for (const Source &s : cfg.apiBibles) {
        auto *li = new QListWidgetItem(s.id + QString::fromUtf8(" — ") + s.name, list);
        putSource(li, s);
        li->setFlags(li->flags() | Qt::ItemIsUserCheckable);
        li->setCheckState(Qt::Checked);
    }

    auto *foot = new QHBoxLayout;
    foot->addWidget(hint(t("The keys stay on this computer: they aren't in the library, shared Pillar files, or what the remote sees.")), 1);
    auto *cancel = Style::button(t("Cancel"), QString(), d);
    auto *save = Style::button(t("Save"), QString(), d, true);
    save->setObjectName("onlineSave");
    foot->addWidget(cancel);
    foot->addWidget(save);
    v->addLayout(foot);

    // ----- wiring -----
    connect(esvShow, &QCheckBox::toggled, esvKey, [esvKey](bool on) { esvKey->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password); });
    connect(apiShow, &QCheckBox::toggled, apiKey, [apiKey](bool on) { apiKey->setEchoMode(on ? QLineEdit::Normal : QLineEdit::Password); });
    QPointer<QLabel> esvSt = esvStatus, apiSt = apiStatus;
    connect(esvTest, &QPushButton::clicked, d, [this, esvKey, esvSt] {
        if (esvKey->text().trimmed().isEmpty()) { esvSt->setText(t("Paste your ESV key first.")); return; }
        esvSt->setText(t(QString::fromUtf8("Checking …")));
        online_->testEsv(esvKey->text(), [esvSt](bool ok, const QString &msg) {
            if (!esvSt) return;
            esvSt->setText((ok ? QString::fromUtf8("✓ ") : QString::fromUtf8("✕ ")) + msg);
            esvSt->setStyleSheet(ok ? "color:#6fcf7f" : "color:#ff8a80");
        });
    });
    auto applyFilter = [list, filter] {
        const QString f = filter->text().trimmed();
        for (int i = 0; i < list->count(); ++i) list->item(i)->setHidden(!f.isEmpty() && !list->item(i)->text().contains(f, Qt::CaseInsensitive));
    };
    connect(filter, &QLineEdit::textChanged, d, applyFilter);
    QPointer<QListWidget> lp = list;
    connect(apiLoad, &QPushButton::clicked, d, [this, apiKey, apiSt, lp, applyFilter] {
        if (apiKey->text().trimmed().isEmpty()) { apiSt->setText(t("Paste your API.Bible key first.")); return; }
        apiSt->setText(t(QString::fromUtf8("Asking API.Bible …")));
        online_->listApiBibles(apiKey->text(), [apiSt, lp, applyFilter](bool ok, const QString &msg, std::vector<Source> found) {
            if (!apiSt || !lp) return;
            if (!ok) {
                apiSt->setText(QString::fromUtf8("✕ ") + msg);
                apiSt->setStyleSheet("color:#ff8a80");
                return;
            }
            QSet<QString> ticked;
            for (int i = 0; i < lp->count(); ++i)
                if (lp->item(i)->checkState() == Qt::Checked) ticked.insert(lp->item(i)->data(Qt::UserRole).toString());
            std::stable_sort(found.begin(), found.end(), [](const Source &a, const Source &b) {
                if ((a.lang == "en") != (b.lang == "en")) return a.lang == "en";
                return QString::localeAwareCompare(a.id, b.id) < 0;
            });
            lp->clear();
            for (const Source &s : found) {
                auto *li = new QListWidgetItem(s.id + QString::fromUtf8(" — ") + s.name + (s.language.isEmpty() ? QString() : QString::fromUtf8(" · ") + s.language), lp);
                li->setToolTip(s.description);
                putSource(li, s);
                li->setFlags(li->flags() | Qt::ItemIsUserCheckable);
                li->setCheckState(ticked.contains(s.apiId) ? Qt::Checked : Qt::Unchecked);
            }
            apiSt->setText(QString::fromUtf8("✓ ") + t(QString("Your key gives %1 Bibles. Tick the ones you want.").arg(found.size())));
            apiSt->setStyleSheet("color:#6fcf7f");
            applyFilter();
        });
    });
    connect(cancel, &QPushButton::clicked, d, &QDialog::close);
    connect(save, &QPushButton::clicked, d, [this, d, esvKey, esvOn, apiKey, list] {
        OnlineBible::Config c = online_->config();
        c.esvKey = esvKey->text().trimmed();
        c.esvOn = esvOn->isChecked();
        c.apiKey = apiKey->text().trimmed();
        c.apiBibles.clear();
        // Each translation needs its own short name (it goes after every reference): not one Pillar has already
        QSet<QString> used = {"ESV"};
        for (const BibleInfo &bi : bibleLib_.list())
            if (!bi.online) used.insert(bi.id.toUpper());
        for (int i = 0; i < list->count(); ++i) {
            if (list->item(i)->checkState() != Qt::Checked) continue;
            Source s = getSource(list->item(i));
            QString base = s.id.trimmed().toUpper();
            if (base.isEmpty()) base = "API";
            QString id = base;
            for (int n = 2; used.contains(id); ++n) id = QString("%1-%2").arg(base).arg(n);
            used.insert(id);
            s.id = id;
            c.apiBibles.push_back(s);
        }
        QString err;
        if (!c.save(&err)) { Style::toast(this, t("Could not save") + ": " + err); return; }
        online_->setConfig(c);
        fillBibleSelect();
        // the translation in use: gone (back to the KJV), or new keys (read again)
        if (bible_) {
            bool listed = false;
            for (const BibleInfo &bi : bibleLib_.list()) listed = listed || bi.id == bible_->id;
            if (!listed) loadBible("KJV");
            else if (online_->isOnline(bible_->id)) loadBible(bible_->id);
        }
        Style::toast(this, t("Online Bibles saved"));
        d->close();
    });
    connect(d, &QObject::destroyed, this, [this] { onlineDlg_ = nullptr; });
    Style::fitToScreen(d, 760, 760);
    d->show();
}

// A chapter arrived: show it where something was waiting for it
void ControlWindow::onlineLoaded(const QString &id, int book, int chapter) {
    paintBibleCredit();   // the publisher's notice comes with the first chapter
    if (bible_ && bible_->id == id && bv_.book == book && bv_.chapter == chapter && bvSlides_.empty()) {
        showChapter(book, chapter, bv_.sel, bv_.only);
        if (bibleLoading_ && refHint_) refHint_->setText(hintBeforeLoading_);
        bibleLoading_ = false;
    }
    if (cur_.on && cur_.kind == "bible" && slides_.empty()) {
        Json *it = curItem();
        const QString itemBible = it && pj::truthy(pj::at(*it, "bibleId")) ? pj::str(*it, "bibleId") : (bible_ ? bible_->id : QString());
        if (it && itemBible == id && pj::integer(*it, "book") == book && pj::integer(*it, "chapter", 1) == chapter) {
            const bool wasLive = liveKey_ == cur_.key;
            const int at = std::max(0, liveIdx_);
            rebuildCur();
            if (wasLive && !slides_.empty()) goLive(std::min(at, int(slides_.size()) - 1));
        }
    }
}

// Under the verses: whose text it is, with the link the publisher asks for
void ControlWindow::paintBibleCredit() {
    if (!bibleCredit_) return;
    const Source *s = bible_ ? online_->source(bible_->id) : nullptr;
    if (!s) {
        // a Bible on this computer whose licence asks for a credit (CC BY-SA: the LSV, the FBV)
        const QString c = bible_ ? bible_->copyright.trimmed() : QString();
        if (c.isEmpty() || c.startsWith("Public domain")) {
            bibleCredit_->hide();
            return;
        }
        bibleCredit_->setText(c.section(". ", 0, 0).toHtmlEscaped());
        bibleCredit_->setToolTip(c);
        bibleCredit_->show();
        return;
    }
    const QString a = "<a style='color:#8fb4ff' href='%1'>%2</a>";
    if (s->service == Service::Esv) {
        bibleCredit_->setText(QString::fromUtf8("ESV® · ") + a.arg("https://www.esv.org/", "esv.org"));
        bibleCredit_->setToolTip(QString::fromUtf8(OnlineBible::kEsvCopyright));
    } else {
        bibleCredit_->setText(s->id.toHtmlEscaped() + QString::fromUtf8(" · ") + t("from") + " " + a.arg("https://api.bible/", "API.Bible"));
        bibleCredit_->setToolTip(s->copyright.isEmpty() ? s->name : s->copyright);
    }
    bibleCredit_->show();
}
