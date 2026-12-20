#include "OnlineBibleClient.h"

#include "core/I18n.h"

#include <QDateTime>
#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QUrlQuery>
#include <QUuid>

using namespace OnlineBible;

namespace {

QString gEsv = "https://api.esv.org", gApi = "https://rest.api.bible", gFums = "https://fums.api.bible";
constexpr int kTimeoutMs = 20000;
// Crossway allows 60 requests a minute and 1,000 an hour; Pillar stays under both
constexpr int kPerMinute = 50, kPerHour = 900;

QNetworkRequest request(const QUrl &url) {
    QNetworkRequest req(url);
    req.setTransferTimeout(kTimeoutMs);
    req.setHeader(QNetworkRequest::UserAgentHeader, "Pillar");
    return req;
}

QString problem(Service service, QNetworkReply *r) {
    const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const bool esv = service == Service::Esv;
    if (code == 401 || (esv && code == 403))
        return esv ? I18n::t("The ESV key wasn't accepted. Check it in Online Bibles.")
                   : I18n::t("The API.Bible key wasn't accepted. Check it in Online Bibles.");
    if (code == 403) return I18n::t("This Bible isn't in your API.Bible plan. Add it on api.bible under Plan ▸ Edit Bible Licenses.");
    if (code == 404) return esv ? I18n::t("The ESV service doesn't have that passage.") : I18n::t("API.Bible doesn't have this chapter in this Bible.");
    if (code == 429)
        return esv ? I18n::t("The ESV service says too many requests. Wait a minute and try again.")
                   : I18n::t("API.Bible says this month's requests are used up.");
    if (code >= 500) return (esv ? QString("api.esv.org") : QString("api.bible")) + ": " + I18n::t("the service isn't working right now. Try again soon.");
    if (r->error() != QNetworkReply::NoError)
        return I18n::t(esv ? "Couldn't reach the ESV service" : "Couldn't reach API.Bible") + ": " + r->errorString();
    return code ? QString("HTTP %1").arg(code) : QString();
}

}  // namespace

void OnlineBibleClient::setEndpoints(const QString &esv, const QString &apiBible, const QString &fums) {
    gEsv = esv;
    gApi = apiBible;
    gFums = fums;
}

OnlineBibleClient::OnlineBibleClient(QObject *parent) : QObject(parent), net_(new QNetworkAccessManager(this)) {
    cfg_ = Config::load();
    sources_ = cfg_.sources();
    sessionId_ = QUuid::createUuid().toString(QUuid::WithoutBraces);
    wait_.setSingleShot(true);
    connect(&wait_, &QTimer::timeout, this, &OnlineBibleClient::pump);
}

void OnlineBibleClient::setConfig(const Config &c) {
    // A translation whose key or source changed starts again from nothing
    for (auto it = bibles_.begin(); it != bibles_.end();) {
        const Source *before = source(it.key());
        bool same = false;
        for (const Source &s : c.sources())
            if (before && s.id == before->id && s.apiId == before->apiId)
                same = s.service == Service::Esv ? c.esvKey == cfg_.esvKey : c.apiKey == cfg_.apiKey;
        if (!same) {
            cache_.forget(it.key());
            it = bibles_.erase(it);
        } else {
            ++it;
        }
    }
    cfg_ = c;
    sources_ = cfg_.sources();
}

const Source *OnlineBibleClient::source(const QString &id) const {
    for (const Source &s : sources_)
        if (s.id == id) return &s;
    return nullptr;
}

std::vector<BibleInfo> OnlineBibleClient::list() const {
    std::vector<BibleInfo> out;
    for (const Source &s : sources_) {
        BibleInfo bi;
        bi.id = s.id;
        bi.name = s.name;
        bi.lang = s.lang;
        bi.online = true;
        out.push_back(bi);
    }
    return out;
}

std::shared_ptr<Bible> OnlineBibleClient::bible(const QString &id) {
    const Source *s = source(id);
    if (!s || !model_) return nullptr;
    auto it = bibles_.find(id);
    if (it != bibles_.end()) return it.value();
    auto b = skeleton(*model_, *s);
    bibles_.insert(id, b);
    return b;
}

QString OnlineBibleClient::jobKey(const Job &j) const { return QString("%1|%2|%3|%4").arg(j.id).arg(j.book).arg(j.chapter).arg(j.unit.lo); }

bool OnlineBibleClient::ensure(const QString &id, int book, int chapter, int start, int end) {
    const Source *s = source(id);
    auto b = bible(id);
    if (!s || !b || book < 0 || book >= int(b->books.size()) || chapter < 1 || chapter > b->chapterCount(book)) return true;
    const Service service = s->service;
    const std::vector<Unit> us = units(*b, service, book, chapter);
    if (!start) { start = 1; end = b->verseCount(book, chapter); }
    if (!end) end = start;
    // The ESV in halves (a short book): only the half holding the first verse wanted
    if (service == Service::Esv && us.size() > 1)
        for (const Unit &u : us)
            if (start >= u.lo && start <= u.hi) end = std::min(end, u.hi);
    bool here = true;
    for (const Unit &u : us) {
        if (u.hi < start || u.lo > end) continue;
        if (cache_.has(id, book, chapter, u.lo)) {
            cache_.touch(id, book, chapter, u.lo);
            continue;
        }
        here = false;
        Job j{id, book, chapter, u};
        if (pending_.contains(jobKey(j))) continue;
        pending_.insert(jobKey(j));
        queue_.push_back(j);
    }
    if (!here) pump();
    return here;
}

bool OnlineBibleClient::allowedNow() {
    const qint64 now = QDateTime::currentMSecsSinceEpoch();
    while (!sent_.empty() && now - sent_.front() > 3600 * 1000) sent_.pop_front();
    int lastMinute = 0;
    for (qint64 t : sent_) if (now - t < 60 * 1000) ++lastMinute;
    return lastMinute < kPerMinute && int(sent_.size()) < kPerHour;
}

void OnlineBibleClient::pump() {
    while (!queue_.empty()) {
        if (!allowedNow()) {
            if (!wait_.isActive()) wait_.start(5000);
            return;
        }
        Job j = queue_.front();
        queue_.pop_front();
        start(j);
    }
}

void OnlineBibleClient::start(const Job &j) {
    const Source *s = source(j.id);
    if (!s) { pending_.remove(jobKey(j)); return; }
    sent_.push_back(QDateTime::currentMSecsSinceEpoch());
    QNetworkReply *r = nullptr;
    if (s->service == Service::Esv) {
        QUrl url(gEsv + "/v3/passage/text/");
        QUrlQuery q;
        q.addQueryItem("q", esvQuery(j.book, j.chapter, j.unit));
        for (const char *off : {"include-passage-references", "include-footnotes", "include-footnote-body", "include-headings",
                                "include-short-copyright", "include-copyright", "include-audio-link", "indent-poetry"})
            q.addQueryItem(off, "false");
        for (const char *on : {"include-verse-numbers", "include-first-verse-numbers", "include-selahs"}) q.addQueryItem(on, "true");
        for (const char *zero : {"indent-paragraphs", "indent-declares", "indent-psalm-doxology", "line-length"}) q.addQueryItem(zero, "0");
        url.setQuery(q);
        QNetworkRequest req = request(url);
        req.setRawHeader("Authorization", "Token " + cfg_.esvKey.toUtf8());
        r = net_->get(req);
    } else {
        QUrl url(gApi + "/v1/bibles/" + QUrl::toPercentEncoding(s->apiId) + "/chapters/" + usfmCode(j.book) + "." + QString::number(j.chapter));
        QUrlQuery q;
        q.addQueryItem("content-type", "text");
        q.addQueryItem("include-notes", "false");
        q.addQueryItem("include-titles", "false");
        q.addQueryItem("include-chapter-numbers", "false");
        q.addQueryItem("include-verse-numbers", "true");
        q.addQueryItem("include-verse-spans", "false");
        url.setQuery(q);
        QNetworkRequest req = request(url);
        req.setRawHeader("api-key", cfg_.apiKey.toUtf8());
        r = net_->get(req);
    }
    connect(r, &QNetworkReply::finished, this, [this, j, r] { finished(j, r); });
}

void OnlineBibleClient::finished(const Job &j, QNetworkReply *r) {
    r->deleteLater();
    pending_.remove(jobKey(j));
    const Source *s = source(j.id);
    auto b = bibles_.value(j.id);
    if (!s || !b) return;   // removed meanwhile
    const Service service = s->service;
    const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    const QByteArray body = r->readAll();
    if (r->error() != QNetworkReply::NoError || code != 200) {
        emit failed(j.id, problem(service, r));
        pump();
        return;
    }
    std::map<int, QString> verses;
    QString err, copyright, token;
    const bool ok = service == Service::Esv ? parseEsv(body, verses, &err) : parseApiBible(body, verses, &copyright, &token, &err);
    if (!ok) {
        emit failed(j.id, err);
        pump();
        return;
    }
    if (!token.isEmpty()) reportFums(token);
    if (!copyright.isEmpty())
        for (Source &c : cfg_.apiBibles)
            if (c.id == j.id && c.copyright != copyright) {
                c.copyright = copyright;
                cfg_.save();
                sources_ = cfg_.sources();
                break;
            }
    auto &ch = b->books[j.book].chapters[j.chapter - 1];
    // Only the verses asked for are kept (a whole chapter, or the half of a short book)
    Unit u = j.unit;
    const bool wholeChapter = u.lo == 1 && u.hi >= int(ch.size());
    for (const auto &[n, text] : verses) {
        if (n < u.lo || (!wholeChapter && n > u.hi)) continue;
        if (n > int(ch.size())) ch.resize(n);   // this translation numbers one more verse here
        ch[n - 1] = text;
        u.hi = std::max(u.hi, n);
    }
    int bookTotal = 0;
    for (const auto &c : b->books[j.book].chapters) bookTotal += int(c.size());
    for (const VerseCache::Entry &gone : cache_.add({j.id, j.book, j.chapter, u, service == Service::Esv}, bookTotal)) {
        auto gb = bibles_.value(gone.bible);
        if (!gb) continue;
        auto &gch = gb->books[gone.book].chapters[gone.chapter - 1];
        for (int v = gone.unit.lo; v <= gone.unit.hi && v <= int(gch.size()); ++v) gch[v - 1].clear();
    }
    emit loaded(j.id, j.book, j.chapter);
    pump();
}

// API.Bible's fair-use report for programs that aren't web pages: the token from the reply, an
// anonymous id for this computer and one for this run of Pillar. No name or address is sent.
void OnlineBibleClient::reportFums(const QString &token) {
    if (cfg_.deviceId.isEmpty()) {
        cfg_.deviceId = QUuid::createUuid().toString(QUuid::WithoutBraces);
        cfg_.save();
    }
    QUrl url(gFums + "/f3");
    QUrlQuery q;
    q.addQueryItem("t", token);
    q.addQueryItem("dId", cfg_.deviceId);
    q.addQueryItem("sId", sessionId_);
    url.setQuery(q);
    QNetworkReply *r = net_->get(request(url));
    connect(r, &QNetworkReply::finished, r, &QObject::deleteLater);
}

void OnlineBibleClient::testEsv(const QString &key, std::function<void(bool, const QString &)> done) {
    QUrl url(gEsv + "/v3/passage/text/");
    QUrlQuery q;
    q.addQueryItem("q", "43011035");   // John 11:35, the shortest verse
    q.addQueryItem("include-passage-references", "false");
    q.addQueryItem("include-footnotes", "false");
    q.addQueryItem("include-headings", "false");
    url.setQuery(q);
    QNetworkRequest req = request(url);
    req.setRawHeader("Authorization", "Token " + key.trimmed().toUtf8());
    QNetworkReply *r = net_->get(req);
    connect(r, &QNetworkReply::finished, this, [r, done] {
        r->deleteLater();
        const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        std::map<int, QString> v;
        QString err;
        if (code == 200 && parseEsv(r->readAll(), v, &err)) done(true, I18n::t("The ESV key works."));
        else done(false, err.isEmpty() || code != 200 ? problem(Service::Esv, r) : err);
    });
}

void OnlineBibleClient::listApiBibles(const QString &key, std::function<void(bool, const QString &, std::vector<Source>)> done) {
    QNetworkRequest req = request(QUrl(gApi + "/v1/bibles"));
    req.setRawHeader("api-key", key.trimmed().toUtf8());
    QNetworkReply *r = net_->get(req);
    connect(r, &QNetworkReply::finished, this, [r, done] {
        r->deleteLater();
        const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        if (code != 200) return done(false, problem(Service::ApiBible, r), {});
        QString err;
        std::vector<Source> list = parseApiBibleList(r->readAll(), &err);
        if (list.empty()) return done(false, err.isEmpty() ? I18n::t("Your API.Bible key gives no Bibles yet.") : err, {});
        done(true, QString(), list);
    });
}
