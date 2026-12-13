# PulpitShow Remote (Android)

An Android app that controls [PulpitShow](../desktop/PulpitShow) over Wi-Fi.

## Install

Copy `releases/PulpitShowRemote-1.0.0.apk` (at the top of this repository) to the phone and open it. Android asks you to allow installing apps from that source (Files, Chrome, Drive…) the first time. Android 7.0 or newer is needed.

## Connect

1. In PulpitShow on the computer, click **📱 Remote** and turn on **Allow phones to control PulpitShow**.
2. Put the phone on the same Wi-Fi network as the computer.
3. Open PulpitShow Remote, tap **Find** (or type the address shown in PulpitShow), enter the PIN, and tap **Connect**.

The app remembers the computer and connects again by itself next time. If the Wi-Fi drops, it keeps retrying.

If **Find** shows nothing, type the address. Some church and guest Wi-Fi networks block devices from seeing each other ("client isolation"); then the phone can't reach the computer at all and you need a different network or a hotspot.

## What it does

- **Prev / Next** (big buttons, or the phone's **volume buttons**), plus Bluetooth clickers that send Page Up/Down.
- A small **live picture** of what the audience sees, with the live slide's name and Black / Text hidden / Output off badges.
- **Black**, **Hide text**, **Clear media**, **Logo** and **Clear all**.
- **Slides:** every slide of the open item with its text and stage notes. Tap one to show it.
- **Playlist:** switch playlists, tap an item to open it, ▶ (or long-press) to show its first slide.
- **Bible:** type a reference (`John 3:16`, `ps 23`, `요 3:16`, `ヨハネ3:16`) and it goes live, or type words to search. Browse book → chapter → verse. Change translation.
- **Songs:** search and open songs, ▶ to show the first slide.
- **Media:** show pictures and videos from your media folders. Play/pause and restart videos.
- **Stage:** turn audience and stage screens on or off, start/pause/reset timers (with live countdowns), pick the stage timer, send or hide a stage message (with flash), and change each stage screen's layout.
- **Macros:** your coloured macro buttons.

The ⋮ menu turns the volume buttons, keep-screen-on and the live picture on or off, and disconnects.

## Build it yourself

Needs JDK 17+ and the Android SDK (Android Studio has both).

```
cd android
./gradlew assembleRelease        # app/build/outputs/apk/release/app-release.apk
./gradlew testDebugUnitTest      # unit tests
```

The release build is signed with your machine's debug key so it installs straight away. To publish on Google Play, set up your own signing key in `app/build.gradle.kts`. An APK signed with a different key can't update an installed one: uninstall the old app first.

The end-to-end test (`EndToEndTest`) drives a real PulpitShow, so it changes what's live: don't run it during a service. Turn Remote on, then run `PULPIT_HOST=<computer address> PULPIT_PIN=<pin> ./gradlew testDebugUnitTest`. It saves screenshots to `app/build/screens/`. Without `PULPIT_HOST` it is skipped.

## How it talks to PulpitShow

Plain HTTP on port 1789 (changeable), PIN in an `X-PIN` header:

| | |
|---|---|
| `GET /api/info` | name and version (no PIN) |
| `GET /api/state` | everything the phone shows, as JSON |
| `GET /api/events` | Server-Sent Events: a `state` event on every change |
| `POST /api/cmd` | `{"cmd": "next"}`, `{"cmd": "slide", "i": 2}`, `{"cmd": "bibleRef", "q": "John 3:16"}`… |
| `GET /api/preview.jpg?w=640` | picture of the live output |

UDP port 1790 answers `PULPITSHOW_DISCOVER` for **Find**. The commands are listed in `desktop/PulpitShow/src/remote-control.js` (`runRemote`).

## Code

```
app/src/main/java/com/pulpitshow/remote/
  MainActivity.kt       activity, volume/clicker keys
  RemoteViewModel.kt    connection, reconnecting, commands, preview
  RemoteClient.kt       HTTP, Server-Sent Events, Wi-Fi discovery
  Model.kt              the state JSON as Kotlin classes, timer maths
  ui/ConnectScreen.kt   find / connect screen
  ui/ControlScreen.kt   live picture, Prev/Next, quick buttons, tabs
  ui/Tabs.kt            Slides, Playlist, Bible, Songs, Media, Stage, Macros
```
