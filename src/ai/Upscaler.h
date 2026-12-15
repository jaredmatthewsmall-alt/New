// AI upscaling of pictures and video frames with OpenVINO, on the NPU (Intel AI Boost), the
// graphics (Intel Arc / Iris Xe) or the processor.
// The model is Real-ESRGAN's compact general model (realesr-general-x4v3, BSD-3-Clause), built
// into Pillar (resources/models, made with tools/make_upscale_model.py). It enlarges ×4; other
// sizes are made by scaling the ×4 result down, which keeps it sharp.
// Pictures are processed in tiles of one fixed size, because the NPU only runs fixed shapes; the
// tiles overlap so their edges don't show.
#pragma once

#include <QImage>
#include <QString>
#include <QStringList>

#include <functional>
#include <memory>

namespace Upscale {

struct Device {
    QString id;      // OpenVINO name: NPU, GPU, GPU.1, CPU
    QString label;   // "NPU — Intel(R) AI Boost"
};

// Whether Pillar was built with OpenVINO (and why not)
bool available(QString *why = nullptr);
// The chips on this computer that can run the model, fastest-for-the-job first (NPU, graphics, processor)
QList<Device> devices();
// "NPU", "Graphics", "Processor" for a device id
QString kind(const QString &id);
// Where compiled models are kept so the NPU only prepares the model once (set at start-up)
void setCacheDir(const QString &dir);

}  // namespace Upscale

class Upscaler {
public:
    Upscaler();
    ~Upscaler();
    // device: an id from Upscale::devices(), or "AUTO" for the first of them
    bool open(const QString &device, QString *error = nullptr);
    bool isOpen() const;
    QString device() const;          // the device in use
    QString deviceLabel() const;

    // The picture enlarged ×4. progress(0..1) is called after each tile; returning false cancels
    // (the result is then null). Transparency is kept (enlarged smoothly).
    QImage upscale4(const QImage &in, const std::function<bool(double)> &progress = {});
    // Enlarged to exactly this size: ×4, then scaled down
    QImage upscaleTo(const QImage &in, QSize size, const std::function<bool(double)> &progress = {});

private:
    struct Impl;
    std::unique_ptr<Impl> d;
};
