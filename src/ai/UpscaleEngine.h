// Inside the upscaler: the AI engines that run the model on one tile at a time.
//   OpenVINO      Intel NPU, Intel graphics, any processor            (Upscaler.cpp)
//   ONNX Runtime  DirectML on any DirectX 12 graphics card (NVIDIA, AMD, Intel), and AMD Ryzen AI
//                 NPUs through AMD's Ryzen AI Software                (OrtUpscale.cpp)
// Each engine takes a 256×256 tile (float RGB 0..1, planar) and gives back 1024×1024.
#pragma once

#include "Upscaler.h"

#include <memory>

namespace UpscaleEngine {

constexpr int kCore = 224, kPad = 16, kTile = kCore + 2 * kPad, kScale = 4;

class Engine {
public:
    virtual ~Engine() = default;
    // How many tiles can be in flight at once
    virtual int slotCount() const = 0;
    // The input of a slot: 3 × kTile × kTile floats
    virtual float *input(int slot) = 0;
    virtual void start(int slot) = 0;
    // Waits for the slot and gives its output: 3 × (kTile·4) × (kTile·4) floats. Throws on failure.
    virtual const float *wait(int slot) = 0;
};

// OpenVINO (NPU, GPU, GPU.1, CPU)
bool ovBuilt();
QList<Upscale::Device> ovDevices();
std::unique_ptr<Engine> ovOpen(const QString &id, QString *error);

// ONNX Runtime: "DML:<adapter>", "AMDNPU", and for testing "ORTCPU" (the DirectML model on the
// processor) and "ORTCPU-NPU" (the NPU's INT8 model on the processor)
bool ortBuilt();
QList<Upscale::Device> ortDevices(bool includeTesting);
std::unique_ptr<Engine> ortOpen(const QString &id, QString *error);
// Why the AMD NPU can't be used here, or empty (for the dialog's hint)
QString amdNpuHint();

extern QString cacheDir;

}  // namespace UpscaleEngine
