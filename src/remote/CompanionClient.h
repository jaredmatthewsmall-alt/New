// Bitfocus Companion: Pillar's macros press Companion's buttons and set its custom variables, so a
// slide or a macro can fire anything Companion controls (vision mixers, PTZ cameras, sound desks, OBS, …).
// It uses Companion's HTTP API (Companion 3 and 4; Settings ▸ Protocols ▸ HTTP Remote Control):
//   POST /api/location/<page>/<row>/<column>/press | down | up | rotate-left | rotate-right | step?step=n
//   POST /api/custom-variable/<name>/value?value=<text>
// settings.companion = { host, port }   (port 8000 is Companion's default)
//
// The other direction, Companion controlling Pillar from a Stream Deck, is the Pillar module for
// Companion (companion-module/ in the source), which talks to Pillar Remote's HTTP API.
#pragma once

#include "core/Common.h"

#include <QObject>
#include <functional>

class QNetworkAccessManager;

class CompanionClient : public QObject {
    Q_OBJECT
public:
    using Done = std::function<void(bool ok, const QString &message)>;

    explicit CompanionClient(QObject *parent = nullptr);
    void setSettings(const Json &companion);
    QString host() const { return host_; }
    int port() const { return port_; }

    // op: press, down, up, rotate-left, rotate-right or step (step: how many steps; negative goes back).
    // Rows and columns count from 0, as Companion shows them (1/0/0 is page 1's top-left button).
    void button(int page, int row, int column, const QString &op, int step = 1, Done done = {});
    void setVariable(const QString &name, const QString &value, Done done = {});
    // Is Companion's web server there, and is its HTTP API turned on?
    void test(Done done);

    static bool validVariableName(const QString &name);

signals:
    // A request from a macro failed (the message says why, in English: translate it to show it)
    void failed(const QString &message);

private:
    void post(const QString &path, const QByteArray &query, Done done);
    QNetworkAccessManager *net_;
    QString host_ = "127.0.0.1";
    int port_ = 8000;
};
