Church presentation software for Windows with a built-in, searchable Bible (KJV, 개역한글, 口語訳): songs, scripture, media, stage display and a phone remote. Native C++ / Qt 6, with GPU-accelerated output (Direct3D 11).

## Download
- **Pillar-Setup-….exe**: the installer. It installs for your Windows user (no administrator needed), adds Desktop and Start-menu shortcuts, and makes `.pillar` playlists open in Pillar.
- **Pillar-Portable-….zip**: no installing. Unzip it anywhere (for example a USB stick) and run `Pillar.exe`.

The program isn't code-signed yet. Windows SmartScreen may say it "protected your PC": click **More info → Run anyway**.

## Requirements
Windows 10 (1809 or later) or Windows 11, 64-bit, and any Direct3D 11 graphics. 8 GB of memory and recent integrated or dedicated graphics are recommended for video backgrounds and several screens.

## Licences
Pillar is released under the MIT licence. It ships Qt (LGPL-3.0) and FFmpeg (LGPL-2.1) as separate, unmodified, replaceable DLLs, and Intel's OpenVINO runtime (Apache-2.0) with the Real-ESRGAN upscaling model (BSD-3-Clause) for AI upscaling. The notices and full licence texts are in the `licenses` folder next to `Pillar.exe` (Help ▸ About Pillar ▸ Licences).

This build was made and tested automatically by GitHub Actions: build, unit tests, and an end-to-end self-test of the packaged program on Direct3D 11.
