// QLC+ (the free lighting program) through its web interface: start QLC+ with web access on
// (qlcplus --web, or "Web access" in its settings) and Pillar's macros can start and stop its
// functions (scenes, chasers, shows, …), press its virtual console buttons, move its sliders,
// step its cue lists and set DMX channels.
// The connection is QLC+'s WebSocket at ws://host:9999/qlcplusWS; messages are text with | between parts.
// settings.qlc = { enabled, host, port, user, password }
#pragma once

#include "core/Common.h"

#include <QHash>
#include <QList>
#include <QObject>
#include <QQueue>
#include <QTimer>

#include <functional>

class QTcpSocket;

// A small WebSocket client (RFC 6455, text messages), enough to talk to QLC+ without another library
class WsClient : public QObject {
    Q_OBJECT
public:
    explicit WsClient(QObject *parent = nullptr);
    void open(const QString &host, int port, const QString &path, const QString &user = QString(), const QString &password = QString());
    void close();
    bool isOpen() const { return open_; }
    void send(const QString &text);

signals:
    void opened();
    void closed(const QString &why);
    void message(const QString &text);

private:
    void onData();
    void sendFrame(int opcode, const QByteArray &payload);
    QTcpSocket *sock_;
    QByteArray buf_, key_, frag_;
    QString host_, path_, user_, password_;
    int port_ = 9999;
    bool open_ = false, handshake_ = false;
    QString why_;
};

class QlcClient : public QObject {
    Q_OBJECT
public:
    struct Item {
        int id = 0;
        QString name, type;
    };

    explicit QlcClient(QObject *parent = nullptr);
    void setSettings(const Json &qlc);
    bool connected() const { return ws_->isOpen() && ready_; }
    QString status() const { return status_; }
    const QList<Item> &functions() const { return functions_; }
    const QList<Item> &widgets() const { return widgets_; }
    void refresh();   // ask QLC+ for its functions and widgets again

    // mode: start, stop or toggle
    void function(int id, const QString &mode);
    // a virtual console widget: a button is pressed (value > 0) or released (0), a slider set to 0–255;
    // a cue list takes PLAY, STOP, NEXT or PREV
    void widget(int id, const QString &value);
    // a DMX channel by its absolute address (universe 1 is 1–512, universe 2 is 513–1024, …)
    void channel(int address, int value);
    // a question with an answer: the reply's parts after "QLC+API|cmd|"
    void ask(const QString &cmd, const QStringList &args, std::function<void(const QStringList &)> reply);

signals:
    void statusChanged();
    void listsChanged();

private:
    void reconnect();
    void onMessage(const QString &m);
    void setStatus(const QString &s);
    WsClient *ws_;
    Json cfg_;
    QString status_ = "Off";
    bool ready_ = false, started_ = false;
    QTimer retry_, poll_;
    QHash<QString, QQueue<std::function<void(const QStringList &)>>> waiting_;
    QList<Item> functions_, widgets_;
};
