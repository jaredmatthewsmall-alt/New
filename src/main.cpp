// Pillar: church presentation software with a built-in searchable Bible.
// Starts one copy of the program (a second start hands its .pillar file to the first and quits),
// loads the library, and opens the control window. Output windows open from the Show button.
#include "core/I18n.h"
#include "core/Store.h"
#include "output/ScreenManager.h"
#include "remote/RemoteServer.h"
#include "render/MediaLayer.h"
#include "render/gpu/Gpu.h"
#include "ui/ControlWindow.h"
#include "ui/Shortcuts.h"
#include "ui/Style.h"

#include <QApplication>
#include <QDir>
#include <QFileInfo>
#include <QIcon>
#include <QLocalServer>
#include <QLocalSocket>
#include <QRegularExpression>
#include <QTimer>

void pillarSelfTest(ControlWindow *w, const QString &dir);

namespace {

// A .pillar (or old .pulpit) playlist or a .pillarpack passed on the command line, e.g. by double-clicking it
QString playlistArg(const QStringList &args) {
    for (int i = 1; i < args.size(); ++i) {
        const QString &a = args[i];
        if ((a.endsWith(".pillar", Qt::CaseInsensitive) || a.endsWith(".pulpit", Qt::CaseInsensitive) || a.endsWith(".pillarpack", Qt::CaseInsensitive)) &&
            QFileInfo::exists(a))
            return QFileInfo(a).absoluteFilePath();
    }
    return QString();
}

QString instanceName() {
    QString user = qEnvironmentVariable("USERNAME", qEnvironmentVariable("USER", "user"));
    user.remove(QRegularExpression("[^A-Za-z0-9_-]"));
    return "Pillar-single-instance-" + user;
}

}  // namespace

int main(int argc, char *argv[]) {
    QApplication::setHighDpiScaleFactorRoundingPolicy(Qt::HighDpiScaleFactorRoundingPolicy::PassThrough);
    QApplication app(argc, argv);
    QApplication::setApplicationName("Pillar");
    QApplication::setOrganizationName("Pillar");
    QApplication::setApplicationVersion(PILLAR_VERSION);
    QApplication::setWindowIcon(QIcon(":/pillar/icon.png"));

    const QString startFile = playlistArg(app.arguments());

    // ----- one copy at a time -----
    {
        QLocalSocket probe;
        probe.connectToServer(instanceName());
        if (probe.waitForConnected(400)) {
            probe.write((startFile.isEmpty() ? QString("focus") : "open " + startFile).toUtf8());
            probe.flush();
            probe.waitForBytesWritten(1000);
            probe.disconnectFromServer();
            return 0;
        }
    }
    QLocalServer::removeServer(instanceName());
    QLocalServer instance;
    instance.listen(instanceName());

    Style::apply(app);

    Store::migrateOldData();
    store().load();
    store().migrate();
    I18n::setLang(pj::str(store().settings(), "lang", "en"));

    // Hardware-accelerated drawing (Settings ▸ Hardware acceleration; PILLAR_GPU=0/1 overrides it).
    // Decided once, before the first window, because the graphics API can't change afterwards.
    bool gpu = pj::boolean(Store::readPrefs(), "gpu", true);
    if (qEnvironmentVariableIsSet("PILLAR_GPU")) gpu = qEnvironmentVariable("PILLAR_GPU") != QLatin1String("0");
    Gpu::init(gpu);

    MediaEngine engine;
    ScreenManager screens(&engine);
    RemoteServer remote;
    ControlWindow w(&engine, &screens, &remote);
    w.show();

    QObject::connect(&instance, &QLocalServer::newConnection, &w, [&] {
        while (QLocalSocket *c = instance.nextPendingConnection()) {
            QObject::connect(c, &QLocalSocket::readyRead, &w, [c, &w] {
                const QString msg = QString::fromUtf8(c->readAll());
                if (w.isMinimized()) w.showNormal();
                w.raise();
                w.activateWindow();
                if (msg.startsWith("open ")) w.openFile(msg.mid(5));
            });
            QObject::connect(c, &QLocalSocket::disconnected, c, &QObject::deleteLater);
        }
    });

    if (!startFile.isEmpty()) QTimer::singleShot(600, &w, [&w, startFile] { w.openFile(startFile); });
    if (qEnvironmentVariableIsSet("PILLAR_SELFTEST_DIR")) {
        const QString dir = qEnvironmentVariable("PILLAR_SELFTEST_DIR");
        QTimer::singleShot(0, &w, [&w, dir] { pillarSelfTest(&w, dir); });
    } else {
        QTimer::singleShot(2500, &w, [&w] { pillarOfferShortcuts(&w); });
    }

    const int r = app.exec();
    remote.stop();
    store().saveNow();
    return r;
}
