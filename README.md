<img src="assets/pillar-logo.png" alt="Pillar" width="320">

# Pillar + Pillar Remote

- **[Pillar](https://github.com/jaredmatthewsmall-alt/pillar)** (separate repository): the Windows church presentation app, now a native C++ / Qt 6 program (version 1.2). Its phone-remote server is built in: click **Remote** in the toolbar to turn it on.
- **[android](android)**: **Pillar Remote**, an Android app that controls Pillar over Wi-Fi: Prev/Next (also with the volume buttons), a live picture of the output, slides as pictures with their group colours and labels, songs and presentations, media thumbnails, playlists, the Bible, songs, media, timers, stage messages and macros.
- **[releases/PillarRemote-1.2.0.apk](releases)**: the Android app, ready to install.
- **[desktop/Pillar](desktop/Pillar)**: the older Electron (JavaScript) version of Pillar, kept for reference. The C++ version replaces it and reads the same library; Pillar Remote works with both.

## Getting started

1. Install Pillar 1.2 or newer on the computer (Pillar-Setup or Pillar-Portable from the Pillar repository's releases).
2. Click **Remote**, tick **Allow phones to control Pillar**, and note the 4-digit PIN. Allow Pillar through Windows Firewall on private networks if asked.
3. Install the APK on an Android phone on the same Wi-Fi, open it, tap **Find**, enter the PIN and connect.

See [android/README.md](android/README.md) for details.
