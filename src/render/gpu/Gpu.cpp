#include "Gpu.h"

#include <QDebug>

#ifdef PILLAR_GPU
#include "GpuScene.h"

#include <QQuickWindow>
#include <QtQml/qqml.h>
#endif

namespace {
bool g_wanted = false;
bool g_disabled = false;
QString g_desc, g_why;
}  // namespace

namespace Gpu {

bool available() {
#ifdef PILLAR_GPU
    return true;
#else
    return false;
#endif
}

void init(bool wanted) {
    g_wanted = wanted && available();
#ifdef PILLAR_GPU
    if (!g_wanted) return;
    qmlRegisterType<ImageLayer>("Pillar", 1, 0, "ImageLayer");
#ifdef Q_OS_WIN
    // Direct3D 11 is the native path on Windows (and what hardware video decoding hands over)
    if (!qEnvironmentVariableIsSet("QSG_RHI_BACKEND")) QQuickWindow::setGraphicsApi(QSGRendererInterface::Direct3D11);
#endif
#endif
}

bool enabled() { return g_wanted && !g_disabled; }

void disable(const QString &why) {
    if (g_disabled) return;
    g_disabled = true;
    g_why = why;
    qWarning().noquote() << "Pillar: GPU drawing turned off:" << why;
}

void setDescription(const QString &d) {
    if (g_desc.isEmpty()) g_desc = d;
}

QString describe() {
    if (!available()) return QStringLiteral("not included in this build");
    if (!g_wanted) return QStringLiteral("off");
    if (g_disabled) return QStringLiteral("unavailable (%1)").arg(g_why);
    return g_desc.isEmpty() ? QStringLiteral("on") : g_desc;
}

}  // namespace Gpu
