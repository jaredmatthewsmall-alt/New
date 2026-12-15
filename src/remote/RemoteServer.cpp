#include "RemoteServer.h"

#include <QBuffer>
#include <QHostInfo>
#include <QNetworkInterface>
#include <QTcpServer>
#include <QTcpSocket>
#include <QUdpSocket>
#include <QUrlQuery>

namespace {
constexpr int kDiscoveryPort = 1790;
const char *kTooMany = "Too many wrong PINs. Wait a minute and try again.";

QByteArray statusText(int code) {
    switch (code) {
    case 200: return "OK";
    case 204: return "No Content";
    case 400: return "Bad Request";
    case 401: return "Unauthorized";
    case 404: return "Not Found";
    case 413: return "Payload Too Large";
    case 429: return "Too Many Requests";
    default: return "Internal Server Error";
    }
}

bool constantTimeEqual(const QByteArray &a, const QByteArray &b) {
    if (a.size() != b.size()) return false;
    unsigned char d = 0;
    for (int i = 0; i < a.size(); ++i) d |= uchar(a[i]) ^ uchar(b[i]);
    return d == 0;
}
}  // namespace

RemoteServer::RemoteServer(QObject *parent) : QObject(parent) {
    ping_.setInterval(15000);
    connect(&ping_, &QTimer::timeout, this, [this] {
        for (QTcpSocket *s : std::as_const(clients_)) s->write(": ping\n\n");
    });
    ping_.start();
}

RemoteServer::~RemoteServer() { stop(); }

Json RemoteServer::info() const {
    Json addrs = Json::array();
    for (const QNetworkInterface &ifc : QNetworkInterface::allInterfaces()) {
        if (!(ifc.flags() & QNetworkInterface::IsUp) || (ifc.flags() & QNetworkInterface::IsLoopBack)) continue;
        for (const QNetworkAddressEntry &e : ifc.addressEntries()) {
            QHostAddress a = e.ip();
            if (a.protocol() != QAbstractSocket::IPv4Protocol) continue;
            if (a.toString().startsWith("169.254.")) continue;
            addrs.push_back({{"name", ss(ifc.humanReadableName())}, {"address", ss(a.toString())}});
        }
    }
    return {{"on", server_ != nullptr}, {"port", port_}, {"pin", ss(pin_)}, {"name", ss(QHostInfo::localHostName())},
            {"addresses", addrs}, {"clients", clients_.size()}, {"error", ss(error_)}};
}

void RemoteServer::stop() {
    for (QTcpSocket *s : conns_.keys()) {
        s->disconnect(this);
        s->disconnectFromHost();
        s->deleteLater();
    }
    conns_.clear();
    clients_.clear();
    if (server_) { server_->close(); server_->deleteLater(); server_ = nullptr; }
    if (udp_) { udp_->close(); udp_->deleteLater(); udp_ = nullptr; }
}

void RemoteServer::configure(bool enabled, int port, const QString &pin) {
    if (port <= 0 || port > 65535) port = 1789;
    const bool same = server_ && enabled && port_ == port;
    enabled_ = enabled;
    port_ = port;
    pin_ = pin;
    if (same) { emit changed(); return; }
    stop();
    error_.clear();
    if (!enabled) { emit changed(); return; }
    server_ = new QTcpServer(this);
    if (!server_->listen(QHostAddress::AnyIPv4, quint16(port))) {
        error_ = server_->serverError() == QAbstractSocket::AddressInUseError
                     ? QString("Port %1 is already in use. Pick another port.").arg(port)
                     : server_->errorString();
        server_->deleteLater();
        server_ = nullptr;
        emit changed();
        return;
    }
    connect(server_, &QTcpServer::newConnection, this, [this] {
        while (QTcpSocket *s = server_->nextPendingConnection()) {
            conns_.insert(s, Conn());
            connect(s, &QTcpSocket::readyRead, this, [this, s] { onReadyRead(s); });
            connect(s, &QTcpSocket::disconnected, this, [this, s] {
                conns_.remove(s);
                if (clients_.remove(s)) emit changed();
                s->deleteLater();
            });
        }
    });
    startDiscovery();
    emit changed();
}

void RemoteServer::startDiscovery() {
    udp_ = new QUdpSocket(this);
    if (!udp_->bind(QHostAddress::AnyIPv4, kDiscoveryPort, QUdpSocket::ShareAddress | QUdpSocket::ReuseAddressHint)) {
        udp_->deleteLater();
        udp_ = nullptr;
        return;
    }
    connect(udp_, &QUdpSocket::readyRead, this, [this] {
        while (udp_ && udp_->hasPendingDatagrams()) {
            QByteArray d;
            d.resize(int(udp_->pendingDatagramSize()));
            QHostAddress from;
            quint16 fromPort = 0;
            udp_->readDatagram(d.data(), d.size(), &from, &fromPort);
            if (!d.startsWith("PULPITSHOW_DISCOVER")) continue;
            Json reply = {{"app", "Pillar"}, {"port", port_}, {"name", ss(QHostInfo::localHostName())}};
            udp_->writeDatagram(QByteArray::fromStdString(reply.dump()), from, fromPort);
        }
    });
}

void RemoteServer::setState(const QByteArray &json) {
    if (json == state_) return;
    state_ = json;
    QByteArray ev = "event: state\ndata: " + json + "\n\n";
    for (QTcpSocket *s : std::as_const(clients_)) s->write(ev);
}

void RemoteServer::send(QTcpSocket *s, int code, const QByteArray &body, const QByteArray &type) {
    QByteArray h = "HTTP/1.1 " + QByteArray::number(code) + " " + statusText(code) + "\r\n";
    if (code != 204) h += "Content-Type: " + type + "\r\nContent-Length: " + QByteArray::number(body.size()) + "\r\n";
    h += "Cache-Control: no-store\r\nAccess-Control-Allow-Origin: *\r\nConnection: keep-alive\r\n\r\n";
    s->write(h + body);
}

void RemoteServer::sendJson(QTcpSocket *s, int code, const Json &j) { send(s, code, QByteArray::fromStdString(j.dump())); }

void RemoteServer::onReadyRead(QTcpSocket *s) {
    auto it = conns_.find(s);
    if (it == conns_.end()) return;
    it->buf += s->readAll();
    if (it->sse) { it->buf.clear(); return; }
    // Handle every complete request in the buffer (keep-alive, pipelining)
    for (;;) {
        it = conns_.find(s);
        if (it == conns_.end() || it->sse) return;
        QByteArray &buf = it->buf;
        int end = buf.indexOf("\r\n\r\n");
        if (end < 0) {
            if (buf.size() > 64 * 1024) { s->disconnectFromHost(); }
            return;
        }
        QList<QByteArray> lines = buf.left(end).split('\n');
        QList<QByteArray> first = lines.value(0).trimmed().split(' ');
        if (first.size() < 2) { s->disconnectFromHost(); return; }
        QHash<QByteArray, QByteArray> headers;
        for (int i = 1; i < lines.size(); ++i) {
            int c = lines[i].indexOf(':');
            if (c > 0) headers.insert(lines[i].left(c).trimmed().toLower(), lines[i].mid(c + 1).trimmed());
        }
        qint64 len = headers.value("content-length").toLongLong();
        if (len > 1000000) { sendJson(s, 413, {{"ok", false}, {"error", "Bad request"}}); s->disconnectFromHost(); return; }
        if (buf.size() < end + 4 + len) return;   // wait for the body
        QByteArray body = buf.mid(end + 4, len);
        buf.remove(0, end + 4 + len);
        QByteArray target = first[1];
        int q = target.indexOf('?');
        QByteArray path = q < 0 ? target : target.left(q), query = q < 0 ? QByteArray() : target.mid(q + 1);
        handle(s, first[0].toUpper(), path, query, headers, body);
    }
}

bool RemoteServer::authorised(QTcpSocket *s, const QHash<QByteArray, QByteArray> &headers) {
    const QString ip = s->peerAddress().toString();
    const qint64 now = nowMs();
    auto f = fails_.find(ip);
    if (f != fails_.end() && f->until && f->until <= now) { fails_.erase(f); f = fails_.end(); }   // lock-out is over
    if (f != fails_.end() && f->until > now) { sendJson(s, 429, {{"ok", false}, {"error", kTooMany}}); return false; }
    const QByteArray want = pin_.toUtf8(), got = headers.value("x-pin");
    if (want.isEmpty() || constantTimeEqual(got, want)) { fails_.remove(ip); return true; }
    Fail &rec = fails_[ip];
    rec.n += 1;
    rec.until = rec.n >= 5 ? now + 60000 : 0;
    sendJson(s, rec.n >= 5 ? 429 : 401, {{"ok", false}, {"error", rec.n >= 5 ? kTooMany : "Wrong PIN"}});
    return false;
}

void RemoteServer::handle(QTcpSocket *s, const QByteArray &method, const QByteArray &path, const QByteArray &query,
                          const QHash<QByteArray, QByteArray> &headers, const QByteArray &body) {
    if (method == "OPTIONS") {
        s->write("HTTP/1.1 204 No Content\r\nAccess-Control-Allow-Origin: *\r\nAccess-Control-Allow-Headers: X-PIN, Content-Type\r\n"
                 "Access-Control-Allow-Methods: GET, POST, OPTIONS\r\nContent-Length: 0\r\n\r\n");
        return;
    }
    if (path == "/" || path == "/api/hello") {
        sendJson(s, 200, {{"app", "Pillar"}, {"name", ss(QHostInfo::localHostName())}, {"port", port_}});
        return;
    }
    if (!path.startsWith("/api/")) { sendJson(s, 404, {{"ok", false}, {"error", "Not found"}}); return; }
    if (!authorised(s, headers)) return;
    if (path == "/api/state" && method == "GET") { send(s, 200, state_); return; }
    if (path == "/api/preview.jpg") {
        int w = QUrlQuery(QString::fromUtf8(query)).queryItemValue("w").toInt();
        if (w <= 0) w = 640;
        w = std::clamp(w, 160, 1920);
        QImage img = previewProvider ? previewProvider(w) : QImage();
        if (img.isNull()) { sendJson(s, 404, {{"ok", false}, {"error", "Nothing to show"}}); return; }
        if (img.width() > w) img = img.scaledToWidth(w, Qt::SmoothTransformation);
        QByteArray jpg;
        QBuffer b(&jpg);
        b.open(QIODevice::WriteOnly);
        img.convertToFormat(QImage::Format_RGB32).save(&b, "JPEG", 72);
        send(s, 200, jpg, "image/jpeg");
        return;
    }
    if (path == "/api/events" && method == "GET") {
        s->write("HTTP/1.1 200 OK\r\nContent-Type: text/event-stream\r\nCache-Control: no-cache\r\nConnection: keep-alive\r\n"
                 "Access-Control-Allow-Origin: *\r\n\r\n");
        s->write("retry: 2000\n\nevent: state\ndata: " + state_ + "\n\n");
        conns_[s].sse = true;
        clients_.insert(s);
        emit changed();
        return;
    }
    if (path == "/api/cmd" && method == "POST") {
        Json cmd = Json::parse(body.isEmpty() ? QByteArray("{}").toStdString() : body.toStdString(), nullptr, false);
        if (cmd.is_discarded() || !cmd.is_object() || !pj::at(cmd, "cmd").is_string()) {
            sendJson(s, 400, {{"ok", false}, {"error", "Bad request"}});
            return;
        }
        if (pj::str(cmd, "cmd") == "ping") { sendJson(s, 200, {{"ok", true}}); return; }
        Json r = commandHandler ? commandHandler(cmd) : Json{{"ok", false}, {"error", "Pillar is not ready"}};
        sendJson(s, 200, r);
        return;
    }
    sendJson(s, 404, {{"ok", false}, {"error", "Not found"}});
}
