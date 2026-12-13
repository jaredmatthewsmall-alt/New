# Pillar

Church presentation software for Windows with a built-in, searchable King James Bible. It works like FreeShow: you run it from a control window on your laptop, and the slides show full-screen on the projector or TV.

## Running it

- **Quickest:** double-click `Pillar-Portable-1.0.0.exe`. You don't need to install anything. The first launch takes a few seconds while it unpacks.
  - Windows SmartScreen may warn about an unsigned app. Click **More info → Run anyway**.
- **From source:** install Node.js 20+ on Windows, then run in this folder:
  ```
  npm install
  npm start          # run it
  npm run dist       # build an installer + portable .exe into dist/
  ```

## Using it

The control window is laid out like ProPresenter:

- **Left:** your **Playlists** (one per service, such as `2026-12-13`), the **items** in the selected playlist, and **Media** folders.
- **Middle:** the slides of the open item as thumbnails. Click one to show it. The **Size** slider changes the thumbnail size.
- **Bottom drawer:** **Media**, **Bible** and **Songs** tabs. The toolbar buttons open the same tabs.
- **Right:** the live output, video playback controls, Black / Logo, the **Clear** buttons (All, Slide, Media), and the stage display tools.

1. Plug in the projector or TV and set Windows to **Extend** these displays (Win+P).
2. Click **▶ Show** in the toolbar (or press F5). The output opens full-screen on the second screen.
3. **Bible:** type a reference in the Bible drawer, such as `John 3:16`, `jn 3 16`, `1 cor 13:4-7`, `ps 23`, `rom 8:38-9:1` or `jude 24`, and press **Enter** to show it live. Type words to search instead (`faith hope`, or `"still waters"` for an exact phrase). Click a verse to show it, or shift-click to show a range together.
4. **Songs:** open the Songs drawer, then click a song to see its slides. A blank line in the lyrics starts a new slide, and a line like `[Chorus]` labels the slide.
5. **Text:** the **Aa Text** button makes text or announcement slides and adds them to the playlist.
6. **Media:** add images and videos to folders, then click one to show it. Each folder is set to show its media either **full screen** (which clears the slide text, for announcements and countdowns) or as a **background** behind slide text, which loops.
7. **Playlists:** click **＋ Add to playlist** on anything you open. Drag items to reorder them, and double-click a playlist to rename it. Use ⤓ / ⤒ to save a playlist to a `.pillar` file (older `.pulpit` files still open) or open one.
8. Arrow keys step through slides and carry on into the next playlist item.
9. **Theme (◧):** the Shape & Text editor, like ProPresenter's.
   - **Shape:** position, size (with aspect lock), rotation, opacity, corner radius, padding, fill, stroke, shadow, feathering, background blur and visibility. You can also drag and resize the box on the canvas.
   - **Text:** font (lists your installed fonts), weight, size, bold, italic, underline and strikethrough, capitalization, text colour, gradient or image fill, scaling, horizontal and vertical alignment, line and letter spacing, stroke, shadow, and where the scripture reference goes.
   - Presets are included: full screen, lower third, top third, left half and centred card. **Copy Style / Paste Style** copies a look between songs.
   - A style can apply to everything (the default theme), to one song, or to one playlist item.

### Screens (🖥)
The Screen Configuration window works like ProPresenter's.
- **Audience** and **Stage** groups each have an on/off switch, the same as the **Show** and **Stage** toolbar buttons. Add as many screens to each as you need with ＋, such as a main projector, an LED wall and a lobby TV.
- For each screen, set a **name** and an **output**: Automatic, a specific display, or Window for testing. Audience screens also get a **resolution**, and stage screens a **layout**.
- A map shows your connected displays. Click one to send the selected screen there. **Identify: Screens** shows a big number on every display for 3 seconds.

### Timers, messages and macros (right column)
- **Stage:** every stage screen with its layout.
- **Timers:** named timers. Each is a countdown with a duration, a countdown to a time of day, or elapsed time, with an **Allows overrun** option and ⏮ reset / ▶ start. 📺 picks the timer the stage display shows.
- **Messages:** messages to the stage, with an optional flash.
- **Macros:** coloured one-click buttons that run a list of actions: change stage layouts (all screens or one), start, stop or reset timers, choose the stage timer, show or hide a message, clear, black, logo, or turn screens on or off. Ready-made macros include Stage Display – Vocals, Band / Video, Current + Next, Teaching Countdown, Wrap Up and End of service.

### Remote control from a phone (📱)
Run the show from an Android phone with the **Pillar Remote** app (in the `android/` folder of this repository).
1. Click **📱 Remote** in the toolbar and turn on **Allow phones to control Pillar**. The window shows this computer's address, a 6-digit **PIN** and the port (1789).
2. The first time, Windows may ask whether Pillar can use the network. Allow it on **private** networks.
3. On the phone (same Wi-Fi), open Pillar Remote, tap **Find** (or type the address), enter the PIN and tap **Connect**.

From the phone you can step through slides (**Prev / Next**, or the phone's volume buttons), see a small picture of the live output, tap any slide, open playlist items, songs and Bible passages (type `John 3:16`, search words, or browse book → chapter → verse), show media, use **Black**, **Hide text**, **Clear media**, **Logo** and **Clear all**, run macros, start, pause and reset timers, send messages to the stage, change stage layouts, and turn the audience and stage screens on or off. Everything you do on the phone also shows in the control window, and the other way round.

The remote only works on your local network and needs the PIN. **New PIN** makes a new one (connected phones then need it), and turning the switch off stops it completely. After 8 wrong PINs, that device must wait a minute.

### Korean and Japanese
- **Interface language:** choose **File ▸ Language ▸ English / 한국어 / 日本語**. The whole interface switches straight away, including menus, buttons, editors, timers, macros, messages and the stage display labels and clock, and the choice is remembered. Your own content (song lyrics, playlist names, Bible text) is never changed.
- Built-in Bibles: **KJV**, **개역한글 (1961)** and **口語訳 (1955)**. All three are public domain.
- References work in either language: `요 3:16`, `요한복음 3장 16절`, `시편 23편`, `ヨハネ3:16`, `ヨハネによる福音書3章16節`, and full-width digits like `３：１６`.
- Word search works in Korean and Japanese, for example `사랑` or `「主はわたしの牧者」`.
- Songs and text in any language display with Windows' Korean and Japanese fonts (Malgun Gothic, Yu Gothic, Meiryo). Korean lines break between words.
### Keyboard
| Key | Action |
|---|---|
| → ↓ Space PgDn | Next verse/slide (moves on to the next chapter, or the next item in the service) |
| ← ↑ PgUp | Previous |
| B | Black screen on/off |
| C | Hide slide text |
| M | Clear media |
| L | Logo on/off (set the logo in Settings) |
| Esc | Clear everything |
| F5 | Output window on/off |
| Ctrl+F or / | Jump to the Bible search |

Presentation clickers send PgUp/PgDn, so they work too.

### Settings (⚙)
Screens are set up in **🖥 Screens**. Resolution choices per audience screen are 720p, 1080p, 1440p, 4K UHD, DCI 4K, 16:10 and 4:3 sizes, or match the display. Settings also has font, weight, colour, maximum text size, alignment, shadow, scripture reference on/off and position, **lower-third mode** for livestream overlays, transition speed, and a background (solid colour, image, or looping video) with a darken slider.

## Adding other translations
Click **＋** next to the translation picker and choose a JSON file. Two formats are accepted:
- `[{ "name": "Genesis", "chapters": [["verse 1", "verse 2", ...], ...] }, ...]` (or wrapped as `{ "id", "name", "books": [...] }`)
- A flat list: `[{ "book_name": "Genesis", "chapter": 1, "verse": 1, "text": "..." }, ...]` (or `{ "verses": [...] }`)

Only import translations you're licensed to use. KJV, WEB, ASV, YLT, 개역한글 and 口語訳 are public domain. 개역개정, 新改訳 and 新共同訳 are copyrighted. NIV, ESV and NKJV are copyrighted.

## Where your data lives
Songs, the service order and settings are stored in `%APPDATA%\Pillar\library.json`. Imported Bibles are stored in `%APPDATA%\Pillar\bibles\`. If you used Pillar when it was called PulpitShow, it keeps using your old `%APPDATA%\PulpitShow` folder, so nothing is lost.

## Project layout
```
src/main.js        windows, displays, file dialogs, storage
src/control.*      operator window (Bible, songs, text, service order, live controls)
src/render.*       shared slide renderer (1920×1080 stage, auto-fit text, fades)
src/output.*       projector window
src/stage.*        stage/confidence monitor (layouts, timer, messages)
src/timer.js       timer maths shared by control + stage
src/remote.js      phone remote: HTTP + live updates + discovery server (main process)
src/remote-control.js  phone remote: state snapshot and commands (control window)
src/reference.js   Bible reference parser ("1 cor 13:4-7" → verses)
src/bibles/KJV.json, KRV.json (개역한글), JA1955.json (口語訳)
test/*.test.js     npm test
```
