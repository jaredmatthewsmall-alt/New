#include "QlcClient.h"

#include <QCryptographicHash>
#include <QRandomGenerator>
#include <QTcpSocket>
#include <QtEndian>

#include <algorithm>
#include <cstring>

// ---------------------------------------------------------------------------------------------
// WebSocket
// ---------------------------------------------------------------------------------------------

WsClient::WsClient(QObject *parent) : QObject(parent), sock_(new QTcpSocket(this)) {
    connect(sock_, &QTcpSocket::readyRead, this, &WsClient::onData);
    connect(sock_, &QTcpSocket::disconnected, this, [this] {
        const bool was = open_ || handshake_;
        open_ = handshake_ = false;
        if (was) emit closed(why_.isEmpty() ? QString("QLC+ closed the connection") : why_);
    });
    connect(sock_, &QTcpSocket::errorOccurred, this, [this](QAbstractSocket::SocketError e) {
        if (e == QAbstractSocket::RemoteHostClosedError) return;   // handled by disconnected
        const bool was = open_ || handshake_;
        open_ = handshake_ = false;
        const QString why = e == QAbstractSocket::ConnectionRefusedError ? QString("Nothing is answering: is QLC+ running with web access on?")
                            : e == QAbstractSocket::HostNotFoundError    ? QString("Can't find that computer")
                                                                          : sock_->errorString();
        sock_->abort();
        if (!was || why_.isEmpty()) emit closed(why);
    });
    connect(sock_, &QTcpSocket::connected, this, [this] {
        QByteArray raw(16, 0);
        for (auto &c : raw) c = char(QRandomGenerator::global()->bounded(256));
        key_ = raw.toBase64();
        QByteArray req = "GET " + path_.toUtf8() + " HTTP/1.1\r\nHost: " + host_.toUtf8() + ":" + QByteArray::number(port_) +
                         "\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: " + key_ + "\r\nSec-WebSocket-Version: 13\r\n";
        if (!user_.isEmpty()) req += "Authorization: Basic " + (user_ + ":" + password_).toUtf8().toBase64() + "\r\n";
        req += "\r\n";
        handshake_ = true;
        sock_->write(req);
    });
}

void WsClient::open(const QString &host, int port, const QString &path, const QString &user, const QString &password) {
    close();
    host_ = host;
    port_ = port;
    path_ = path;
    user_ = user;
    password_ = password;
    buf_.clear();
    frag_.clear();
    why_.clear();
    sock_->connectToHost(host, quint16(port));
}

void WsClient::close() {
    if (open_) sendFrame(0x8, QByteArray());
    open_ = handshake_ = false;
    sock_->abort();
}

void WsClient::send(const QString &text) {
    if (open_) sendFrame(0x1, text.toUtf8());
}

void WsClient::sendFrame(int opcode, const QByteArray &payload) {
    QByteArray f;
    f.append(char(0x80 | opcode));
    const qsizetype n = payload.size();
    if (n < 126) {
        f.append(char(0x80 | n));
    } else if (n < 65536) {
        f.append(char(0x80 | 126));
        f.append(char(n >> 8));
        f.append(char(n & 0xff));
    } else {
        f.append(char(0x80 | 127));
        for (int i = 7; i >= 0; --i) f.append(char((quint64(n) >> (i * 8)) & 0xff));
    }
    char mask[4];
    const quint32 m = QRandomGenerator::global()->generate();
    std::memcpy(mask, &m, 4);
    f.append(mask, 4);
    QByteArray body = payload;
    for (qsizetype i = 0; i < body.size(); ++i) body[i] = char(body[i] ^ mask[i % 4]);
    f.append(body);
    sock_->write(f);
}

void WsClient::onData() {
    buf_ += sock_->readAll();
    if (handshake_ && !open_) {
        const qsizetype end = buf_.indexOf("\r\n\r\n");
        if (end < 0) {
            if (buf_.size() > 16384) { why_ = "Not a QLC+ web interface"; sock_->abort(); }
            return;
        }
        const QByteArray head = buf_.left(end);
        buf_.remove(0, end + 4);
        const QList<QByteArray> lines = head.split('\n');
        const QByteArray first = lines.value(0).trimmed();
        if (!first.contains(" 101")) {
            why_ = first.contains(" 401") ? QString("QLC+ wants a user name and password") : QString("Not a QLC+ web interface (%1)").arg(QString::fromLatin1(first));
            handshake_ = false;
            sock_->abort();
            emit closed(why_);
            return;
        }
        const QByteArray want = QCryptographicHash::hash(key_ + "258EAFA5-E914-47DA-95CA-C5AB0DC85B11", QCryptographicHash::Sha1).toBase64();
        bool accepted = false;
        for (const QByteArray &l : lines)
            if (l.trimmed().toLower().startsWith("sec-websocket-accept:")) accepted = l.mid(l.indexOf(':') + 1).trimmed() == want;
        if (!accepted) {
            why_ = "Not a QLC+ web interface";
            handshake_ = false;
            sock_->abort();
            emit closed(why_);
            return;
        }
        open_ = true;
        handshake_ = false;
        emit opened();
    }
    while (open_ && buf_.size() >= 2) {
        const quint8 b0 = quint8(buf_[0]), b1 = quint8(buf_[1]);
        const bool fin = b0 & 0x80, masked = b1 & 0x80;
        const int opcode = b0 & 0x0f;
        quint64 len = b1 & 0x7f;
        qsizetype pos = 2;
        if (len == 126) {
            if (buf_.size() < 4) return;
            len = (quint64(quint8(buf_[2])) << 8) | quint8(buf_[3]);
            pos = 4;
        } else if (len == 127) {
            if (buf_.size() < 10) return;
            len = 0;
            for (int i = 0; i < 8; ++i) len = (len << 8) | quint8(buf_[2 + i]);
            pos = 10;
        }
        if (len > 64 * 1024 * 1024) { sock_->abort(); return; }
        const qsizetype need = pos + (masked ? 4 : 0) + qsizetype(len);
        if (buf_.size() < need) return;
        QByteArray payload = buf_.mid(pos + (masked ? 4 : 0), qsizetype(len));
        if (masked)
            for (qsizetype i = 0; i < payload.size(); ++i) payload[i] = char(payload[i] ^ buf_[pos + (i % 4)]);
        buf_.remove(0, need);
        if (opcode == 0x9) { sendFrame(0xA, payload); continue; }   // ping → pong
        if (opcode == 0xA) continue;
        if (opcode == 0x8) {
            why_ = "QLC+ closed the connection";
            sendFrame(0x8, QByteArray());
            sock_->disconnectFromHost();
            return;
        }
        if (opcode == 0x1 || opcode == 0x2 || opcode == 0x0) {
            frag_ += payload;
            if (fin) {
                emit message(QString::fromUtf8(frag_));
                frag_.clear();
            }
        }
    }
}

// ---------------------------------------------------------------------------------------------
// QLC+
// ---------------------------------------------------------------------------------------------

QlcClient::QlcClient(QObject *parent) : QObject(parent), ws_(new WsClient(this)) {
    retry_.setSingleShot(true);
    retry_.setInterval(3000);
    connect(&retry_, &QTimer::timeout, this, &QlcClient::reconnect);
    poll_.setInterval(15000);   // keeps the connection open through routers that drop quiet ones
    connect(&poll_, &QTimer::timeout, this, [this] { ws_->send("POLL"); });
    connect(ws_, &WsClient::opened, this, [this] {
        ready_ = true;
        poll_.start();
        setStatus(QString("Connected to QLC+ at %1").arg(pj::str(cfg_, "host", "127.0.0.1")));
        refresh();
    });
    connect(ws_, &WsClient::closed, this, [this](const QString &why) {
        ready_ = false;
        poll_.stop();
        waiting_.clear();
        setStatus(why);
        if (pj::boolean(cfg_, "enabled")) retry_.start();
    });
    connect(ws_, &WsClient::message, this, &QlcClient::onMessage);
}

void QlcClient::setSettings(const Json &qlc) {
    const Json next = qlc.is_object() ? qlc : Json::object();
    if (started_ && next == cfg_) return;   // failed connections retry on their own
    started_ = true;
    cfg_ = next;
    reconnect();
}

void QlcClient::reconnect() {
    retry_.stop();
    poll_.stop();
    ready_ = false;
    ws_->close();
    if (!pj::boolean(cfg_, "enabled")) {
        functions_.clear();
        widgets_.clear();
        emit listsChanged();
        setStatus("Off");
        return;
    }
    setStatus(QString("Connecting to %1…").arg(pj::str(cfg_, "host", "127.0.0.1")));
    ws_->open(pj::str(cfg_, "host", "127.0.0.1").trimmed(), int(pj::num(cfg_, "port", 9999)), "/qlcplusWS", pj::str(cfg_, "user"), pj::str(cfg_, "password"));
}

void QlcClient::setStatus(const QString &s) {
    if (s == status_) return;
    status_ = s;
    emit statusChanged();
}

void QlcClient::ask(const QString &cmd, const QStringList &args, std::function<void(const QStringList &)> reply) {
    if (!connected()) return;
    waiting_[cmd].enqueue(std::move(reply));
    ws_->send(QStringList({"QLC+API", cmd}).join('|') + (args.isEmpty() ? QString() : "|" + args.join('|')));
}

void QlcClient::onMessage(const QString &m) {
    QStringList parts = m.split('|');
    if (parts.size() < 2 || parts[0] != "QLC+API") return;   // widget and channel updates QLC+ sends to every page
    const QString cmd = parts[1];
    auto it = waiting_.find(cmd);
    if (it == waiting_.end() || it->isEmpty()) return;
    auto cb = it->dequeue();
    if (cb) cb(parts.mid(2));
}

void QlcClient::refresh() {
    auto pairs = [](const QStringList &a) {
        QList<Item> out;
        for (int i = 0; i + 1 < a.size(); i += 2) {
            bool ok = false;
            const int id = a[i].toInt(&ok);
            if (ok) out.append({id, a[i + 1], QString()});
        }
        return out;
    };
    ask("getFunctionsList", {}, [this, pairs](const QStringList &a) {
        functions_ = pairs(a);
        std::sort(functions_.begin(), functions_.end(), [](const Item &x, const Item &y) { return x.name.localeAwareCompare(y.name) < 0; });
        for (int i = 0; i < functions_.size(); ++i) {
            const int id = functions_[i].id;
            ask("getFunctionType", {QString::number(id)}, [this, id](const QStringList &r) {
                for (auto &f : functions_)
                    if (f.id == id) f.type = r.value(0);
                emit listsChanged();
            });
        }
        emit listsChanged();
    });
    ask("getWidgetsList", {}, [this, pairs](const QStringList &a) {
        widgets_ = pairs(a);
        for (int i = 0; i < widgets_.size(); ++i) {
            const int id = widgets_[i].id;
            ask("getWidgetType", {QString::number(id)}, [this, id](const QStringList &r) {
                for (auto &w : widgets_)
                    if (w.id == id) w.type = r.value(0);
                emit listsChanged();
            });
        }
        emit listsChanged();
    });
}

void QlcClient::function(int id, const QString &mode) {
    if (!connected()) return;
    if (mode == "toggle") {
        ask("getFunctionStatus", {QString::number(id)}, [this, id](const QStringList &r) {
            ws_->send(QString("QLC+API|setFunctionStatus|%1|%2").arg(id).arg(r.value(0) == "Running" ? 0 : 1));
        });
        return;
    }
    ws_->send(QString("QLC+API|setFunctionStatus|%1|%2").arg(id).arg(mode == "stop" ? 0 : 1));
}

void QlcClient::widget(int id, const QString &value) {
    if (connected()) ws_->send(QString("%1|%2").arg(id).arg(value));
}

void QlcClient::channel(int address, int value) {
    if (connected()) ws_->send(QString("CH|%1|%2").arg(std::max(1, address)).arg(std::clamp(value, 0, 255)));
}
