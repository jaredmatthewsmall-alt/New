// Switch for hardware-accelerated drawing (see GpuScene.h). Safe to include in any build: when
// Pillar is built without Qt Quick, available() is false and every view draws on the CPU.
#pragma once

#include <QString>

namespace Gpu {
// The GPU path was compiled in (Qt Quick and Qt Shader Tools were found at build time)
bool available();
// Decide once at start-up, before the first window: registers the scene's types and picks the
// graphics API (Direct3D 11 on Windows unless QSG_RHI_BACKEND says otherwise).
void init(bool wanted);
// In use for this run (wanted, compiled in, and no view has failed to start it)
bool enabled();
// Turn the GPU path off for the rest of this run (a view could not start it)
void disable(const QString &why);
// "Direct3D 11 · NVIDIA GeForce …" once a view has drawn, else a short status for Settings
QString describe();
// Called by a scene once it has drawn: remembers the graphics API and adapter for describe()
void setDescription(const QString &d);
}  // namespace Gpu
