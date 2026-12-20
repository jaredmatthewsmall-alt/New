// Reads online translations (the ESV from Crossway, the NLT and others from API.Bible) a chapter at a
// time with the church's own key, keeps at most 500 verses in memory (nothing is written to disk), and
// reports each chapter read from API.Bible to its fair-use counter as its terms ask.
#pragma once

#include "core/OnlineBible.h"

#include <QHash>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <deque>
#include <functional>
#include <memory>

class QNetworkAccessManager;
class QNetworkReply;

class OnlineBibleClient : public QObject {
    Q_OBJECT
public:
    explicit OnlineBibleClient(QObject *parent = nullptr);

    const OnlineBible::Config &config() const { return cfg_; }
    // New keys or translations; `model` gives the books, chapters and verse numbers (the KJV)
    void setConfig(const OnlineBible::Config &c);
    void setModel(std::shared_ptr<Bible> model) { model_ = std::move(model); }

    std::vector<BibleInfo> list() const;
    std::shared_ptr<Bible> bible(const QString &id);   // nullptr if it isn't an online translation
    bool isOnline(const QString &id) const { return source(id) != nullptr; }
    const OnlineBible::Source *source(const QString &id) const;

    // True when every verse from start to end (0 = the whole chapter) is here; otherwise asks for
    // what's missing and says so later with loaded() or failed().
    bool ensure(const QString &id, int book, int chapter, int start = 0, int end = 0);
    bool busy() const { return !pending_.isEmpty() || !queue_.empty(); }
    int versesKept() const { return cache_.total(); }

    // Settings checks: is the key right; which Bibles does the API.Bible key give
    void testEsv(const QString &key, std::function<void(bool ok, const QString &message)> done);
    void listApiBibles(const QString &key, std::function<void(bool ok, const QString &message, std::vector<OnlineBible::Source>)> done);

    // The self-test's stand-in services
    static void setEndpoints(const QString &esv, const QString &apiBible, const QString &fums);

signals:
    void loaded(const QString &id, int book, int chapter);
    void failed(const QString &id, const QString &message);

private:
    struct Job { QString id; int book, chapter; OnlineBible::Unit unit; };
    void pump();
    void start(const Job &j);
    void finished(const Job &j, QNetworkReply *r);
    void reportFums(const QString &token);
    bool allowedNow();
    QString jobKey(const Job &j) const;

    OnlineBible::Config cfg_;
    std::vector<OnlineBible::Source> sources_;
    std::shared_ptr<Bible> model_;
    QHash<QString, std::shared_ptr<Bible>> bibles_;
    OnlineBible::VerseCache cache_;
    QSet<QString> pending_;
    std::deque<Job> queue_;
    std::deque<qint64> sent_;   // when requests went out, for the per-minute and per-hour limits
    QTimer wait_;
    QString sessionId_;
    QNetworkAccessManager *net_;
};
