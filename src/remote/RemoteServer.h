// Pillar Remote: lets the PillarRemote phone app control Pillar over the local Wi-Fi network.
//
//   UDP 1790   "PULPITSHOW_DISCOVER"  ->  {"app":"Pillar","port":1789,"name":"<computer>"}   (the app's Find button)
//   GET  /api/hello        {"app":"Pillar", name, port}   (no PIN needed)
//   GET  /api/state        full state JSON          (header X-PIN: <pin>)
//   GET  /api/events       text/event-stream, "event: state" + the same JSON whenever something changes
//   GET  /api/preview.jpg  picture of the live output (?w=640)
//   POST /api/cmd          {"cmd": "next", ...}  ->  {"ok": true, ...} or {"ok": false, "error": "..."}
//
// The control window owns all state: it pushes state here, and commands are passed to it and answered.
#pragma once

#include "core/Common.h"

#include <QHash>
#include <QImage>
#include <QObject>
#include <QSet>
#include <QTimer>
#include <functional>

class QTcpServer;
class QTcpSocket;
class QUdpSocket;

class RemoteServer : public QObject {
    Q_OBJECT
public:
    explicit RemoteServer(QObject *parent = nullptr);
    ~RemoteServer() override;

    // Answers a command from the phone (runs on the GUI thread)
    std::function<Json(const Json &cmd)> commandHandler;
    // The live picture, at most maxWidth wide (null image = nothing to show)
    std::function<QImage(int maxWidth)> previewProvider;

    // { enabled, port, pin }
    void configure(bool enabled, int port, const QString &pin);
    void setState(const QByteArray &json);
    void stop();

    // { on, port, pin, name, addresses: [{name, address}], clients, error }
    Json info() const;

signals:
    void changed();

private:
    struct Conn {
        QByteArray buf;
        bool sse = false;
    };
    void onReadyRead(QTcpSocket *s);
    void handle(QTcpSocket *s, const QByteArray &method, const QByteArray &path, const QByteArray &query,
                const QHash<QByteArray, QByteArray> &headers, const QByteArray &body);
    bool authorised(QTcpSocket *s, const QHash<QByteArray, QByteArray> &headers);
    void send(QTcpSocket *s, int code, const QByteArray &body, const QByteArray &type = "application/json; charset=utf-8");
    void sendJson(QTcpSocket *s, int code, const Json &j);
    void startDiscovery();

    QTcpServer *server_ = nullptr;
    QUdpSocket *udp_ = nullptr;
    bool enabled_ = false;
    int port_ = 1789;
    QString pin_, error_;
    QByteArray state_ = "{\"ready\":false}";
    QHash<QTcpSocket *, Conn> conns_;
    QSet<QTcpSocket *> clients_;      // open event streams
    struct Fail { int n = 0; qint64 until = 0; };
    QHash<QString, Fail> fails_;
    QTimer ping_;
};
