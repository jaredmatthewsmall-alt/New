#include "CompanionClient.h"

#include <QNetworkAccessManager>
#include <QNetworkReply>
#include <QNetworkRequest>
#include <QRegularExpression>
#include <QUrl>

namespace {
constexpr int kTimeoutMs = 4000;

QString explain(QNetworkReply *r, const QString &what) {
    const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
    if (code == 403) return "Companion's HTTP API is off: in Companion, open Settings ▸ Protocols and turn on HTTP Remote Control";
    if (code == 404) return what;
    if (code >= 400) return QString("Companion answered %1 %2").arg(code).arg(QString::fromUtf8(r->readAll()).left(120).trimmed());
    switch (r->error()) {
    case QNetworkReply::ConnectionRefusedError:
    case QNetworkReply::HostNotFoundError:
    case QNetworkReply::OperationCanceledError:
    case QNetworkReply::TimeoutError:
        return "Can't reach Companion: is it running, and are the computer and port right?";
    default:
        return r->errorString();
    }
}
}  // namespace

CompanionClient::CompanionClient(QObject *parent) : QObject(parent), net_(new QNetworkAccessManager(this)) {}

void CompanionClient::setSettings(const Json &c) {
    host_ = pj::str(c, "host", "127.0.0.1").trimmed();
    if (host_.isEmpty()) host_ = "127.0.0.1";
    port_ = int(pj::num(c, "port", 8000));
    if (port_ < 1 || port_ > 65535) port_ = 8000;
}

bool CompanionClient::validVariableName(const QString &name) {
    static const QRegularExpression re("^[A-Za-z0-9_-]+$");
    return re.match(name).hasMatch();
}

void CompanionClient::post(const QString &path, const QByteArray &query, Done done) {
    QUrl url;
    url.setScheme("http");
    url.setHost(host_);
    url.setPort(port_);
    url.setPath(path);
    if (!query.isEmpty()) url.setQuery(QString::fromUtf8(query));
    QNetworkRequest req(url);
    req.setTransferTimeout(kTimeoutMs);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "text/plain");
    QNetworkReply *r = net_->post(req, QByteArray());
    const QString what = path.startsWith("/api/custom-variable/")
                             ? QString("Companion has no custom variable “%1”: add it in Companion's Variables ▸ Custom Variables").arg(path.section('/', 3, 3))
                             : QString("Companion has no button at %1").arg(path.section('/', 3, 5));
    connect(r, &QNetworkReply::finished, this, [this, r, what, done] {
        r->deleteLater();
        const int code = r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
        // Companion answers 204 "No control" when the place has no button
        const bool noButton = code == 204 && what.startsWith("Companion has no button");
        const bool ok = r->error() == QNetworkReply::NoError && code >= 200 && code < 300 && !noButton;
        const QString msg = ok ? QString() : noButton ? what : explain(r, what);
        if (!ok) emit failed(msg);
        if (done) done(ok, msg);
    });
}

void CompanionClient::button(int page, int row, int column, const QString &op, int step, Done done) {
    static const QStringList ops = {"press", "down", "up", "rotate-left", "rotate-right", "step"};
    const QString o = ops.contains(op) ? op : "press";
    QByteArray q;
    if (o == "step") q = "step=" + QByteArray::number(step);
    post(QString("/api/location/%1/%2/%3/%4").arg(std::max(1, page)).arg(std::max(0, row)).arg(std::max(0, column)).arg(o), q, std::move(done));
}

void CompanionClient::setVariable(const QString &name, const QString &value, Done done) {
    if (!validVariableName(name)) {
        const QString msg = "A Companion variable name uses only letters, digits, - and _";
        emit failed(msg);
        if (done) done(false, msg);
        return;
    }
    post("/api/custom-variable/" + name + "/value", "value=" + QUrl::toPercentEncoding(value), std::move(done));
}

void CompanionClient::test(Done done) {
    // First the web page (is it Companion?), then the API (is HTTP Remote Control on?)
    QUrl url;
    url.setScheme("http");
    url.setHost(host_);
    url.setPort(port_);
    url.setPath("/");
    QNetworkRequest req(url);
    req.setTransferTimeout(kTimeoutMs);
    QNetworkReply *r = net_->get(req);
    connect(r, &QNetworkReply::finished, this, [this, r, done, url]() mutable {
        r->deleteLater();
        if (r->error() != QNetworkReply::NoError && r->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 0) {
            done(false, explain(r, QString()));
            return;
        }
        const bool isCompanion = r->readAll().contains("Companion");
        url.setPath("/api/custom-variable/pillar_connection_test/value");
        QNetworkRequest req2(url);
        req2.setTransferTimeout(kTimeoutMs);
        QNetworkReply *r2 = net_->get(req2);
        connect(r2, &QNetworkReply::finished, this, [r2, done, isCompanion] {
            r2->deleteLater();
            const int code = r2->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt();
            if (code == 403) { done(false, explain(r2, QString())); return; }
            if (code == 0) { done(false, explain(r2, QString())); return; }
            if (!isCompanion && code != 200) { done(false, "Something answered at that address, but it doesn't look like Companion"); return; }
            done(true, "Companion is there and its HTTP API is on");
        });
    });
}
