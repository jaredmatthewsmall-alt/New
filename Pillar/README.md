# Pillar

![Pillar](src/assets/pillar-logo.png)

Church presentation software for **macOS** (and Windows) with a built-in, searchable King James Bible. It works like FreeShow: you run it from a control window on your laptop, and the slides show full-screen on the projector or TV.

## Running it on a Mac

### Minimum requirements
| | Minimum | Recommended |
|---|---|---|
| Mac | Any Intel or Apple Silicon (M1/M2/M3/M4) Mac | Apple Silicon |
| macOS | 10.15 Catalina | 12 Monterey or later |
| Memory | 4 GB | 8 GB |
| Disk | 600 MB free | |
| Displays | One (output opens in a window) | Two or more: Mac + projector/TV |

The app is a single **universal** build, so it runs natively on both Intel and Apple Silicon Macs. A Mac Studio (M1 Max, 32 GB) is far above these minimums.

### Install
1. Open `Pillar-1.0.0-mac-universal.dmg` and drag **Pillar** into **Applications**.
2. The first time only, macOS will block it because it isn't from an identified developer:
   - **Right-click (or Control-click) Pillar ▸ Open ▸ Open.**
   - On macOS 15 Sequoia or later, if there's no Open button: try to open it once, then go to **System Settings ▸ Privacy & Security**, scroll down and click **Open Anyway**.
3. After that it opens normally.

If macOS says **“Pillar is damaged and can't be opened”** (this happens with unsigned builds), open **Terminal** and run:
```
xattr -cr /Applications/Pillar.app
codesign --force --deep --sign - /Applications/Pillar.app
```
Then open Pillar again. The first command removes the “downloaded from the internet” flag; the second gives the app the free ad-hoc signature that Apple Silicon Macs require.

### Build it yourself
- **On GitHub:** every push builds the Mac app automatically (**Actions ▸ Build Pillar for macOS**). Download the `Pillar-mac` artifact from the finished run.
- **On a Mac:** install Node.js 20+, then in this folder:
  ```
  npm install
  npm start           # run it
  npm run dist:mac    # build dist/Pillar-…-mac-universal.dmg (and .zip)
  npm run dist:win    # Windows installer + portable .exe (build on Windows)
  ```

## Using it

The control window is laid out like ProPresenter:

- **Left:** your **Playlists** (one per service, such as `2026-12-13`), the **items** in the selected playlist, and **Media** folders.
- **Middle:** the slides of the open item as thumbnails. Click one to show it. The **Size** slider changes the thumbnail size.
- **Bottom drawer:** **Media**, **Bible** and **Songs** tabs. The toolbar buttons open the same tabs.
- **Right:** the live output, video playback controls, Black / Logo, the **Clear** buttons (All, Slide, Media), and the stage display tools.

1. Plug in the projector or TV. In **System Settings ▸ Displays**, set it to **Extended display** (not Mirror).
2. Click **▶ Show** in the toolbar (or press **⌘↩** / F5). The output covers the whole second screen, above the menu bar and Dock, and doesn't take over your Mac's own screen. While a screen is on, Pillar stops the Mac and displays from going to sleep.
3. **Bible:** type a reference in the Bible drawer, such as `John 3:16`, `jn 3 16`, `1 cor 13:4-7`, `ps 23`, `rom 8:38-9:1` or `jude 24`, and press **Enter** to show it live. Type words to search instead (`faith hope`, or `"still waters"` for an exact phrase). Click a verse to show it, or shift-click to show a range together.
4. **Songs:** open the Songs drawer, then click a song to see its slides. A blank line in the lyrics starts a new slide, and a line like `[Chorus]` labels the slide.
5. **Text:** the **Aa Text** button makes text or announcement slides and adds them to the playlist.
6. **Media:** add images and videos to folders, then click one to show it. Each folder is set to show its media either **full screen** (which clears the slide text, for announcements and countdowns) or as a **background** behind slide text, which loops.
7. **Playlists:** click **＋ Add to playlist** on anything you open. Drag items to reorder them, and double-click a playlist to rename it. Use ⤓ / ⤒ to save a playlist to a `.pillar` file or open one (older `.pulpit` files open too).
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

### Korean and Japanese
- **Interface language:** choose **File ▸ Language ▸ English / 한국어 / 日本語**. The whole interface switches straight away, including menus, buttons, editors, timers, macros, messages and the stage display labels and clock, and the choice is remembered. Your own content (song lyrics, playlist names, Bible text) is never changed.
- Built-in Bibles: **KJV**, **개역한글 (1961)** and **口語訳 (1955)**. All three are public domain.
- References work in either language: `요 3:16`, `요한복음 3장 16절`, `시편 23편`, `ヨハネ3:16`, `ヨハネによる福音書3章16節`, and full-width digits like `３：１６`.
- Word search works in Korean and Japanese, for example `사랑` or `「主はわたしの牧者」`.
- Songs and text in any language display with the Mac's built-in Korean and Japanese fonts (Apple SD Gothic Neo, Hiragino Sans). Korean lines break between words.
### Keyboard
| Key | Action |
|---|---|
| → ↓ Space PgDn | Next verse/slide (moves on to the next chapter, or the next item in the service) |
| ← ↑ PgUp | Previous |
| B | Black screen on/off |
| C | Hide slide text |
| M | Clear media |
| L | Logo on/off (shows the Pillar logo, or your own logo chosen in Settings) |
| Esc | Clear everything |
| ⌘↩ or F5 | Output window on/off (on most Mac keyboards F5 needs **fn**) |
| ⌘F or / | Jump to the Bible search |
| ⌘, | Settings |
| ⌘N / ⌘O / ⌘S | New / open / save playlist |

Presentation clickers send PgUp/PgDn, so they work too.

### Settings (⚙, or Pillar ▸ Settings… ⌘,)
Screens are set up in **🖥 Screens**. Resolution choices per audience screen are 720p, 1080p, 1440p, 4K UHD, DCI 4K, 16:10 and 4:3 sizes, or match the display. Settings also has font, weight, colour, maximum text size, alignment, shadow, scripture reference on/off and position, **lower-third mode** for livestream overlays, transition speed, and a background (solid colour, image, or looping video) with a darken slider.

## Adding other translations
Click **＋** next to the translation picker and choose a JSON file. Two formats are accepted:
- `[{ "name": "Genesis", "chapters": [["verse 1", "verse 2", ...], ...] }, ...]` (or wrapped as `{ "id", "name", "books": [...] }`)
- A flat list: `[{ "book_name": "Genesis", "chapter": 1, "verse": 1, "text": "..." }, ...]` (or `{ "verses": [...] }`)

Only import translations you're licensed to use. KJV, WEB, ASV, YLT, 개역한글 and 口語訳 are public domain. 개역개정, 新改訳 and 新共同訳 are copyrighted. NIV, ESV and NKJV are copyrighted.

## Where your data lives
Songs, the service order and settings are stored in `~/Library/Application Support/Pillar/library.json`. Imported Bibles are stored in `~/Library/Application Support/Pillar/bibles/`. (On Windows: `%APPDATA%\Pillar\`.) Pillar used to be called PulpitShow: the first time Pillar starts, it copies your songs, playlists, settings and imported Bibles from the old PulpitShow folder, which is left as it was. To move your library from a Windows PC, copy `library.json` across; media files you added will need re-adding because their paths differ.

## Project layout
```
src/main.js        windows, displays, file dialogs, storage
src/control.*      operator window (Bible, songs, text, service order, live controls)
src/render.*       shared slide renderer (1920×1080 stage, auto-fit text, fades)
src/output.*       projector window
src/stage.*        stage/confidence monitor (layouts, timer, messages)
src/timer.js       timer maths shared by control + stage
src/reference.js   Bible reference parser ("1 cor 13:4-7" → verses)
src/bibles/KJV.json, KRV.json (개역한글), JA1955.json (口語訳)
test/reference.test.js   npm test
build/adhoc-sign.js      signs the Mac app so it runs on Apple Silicon
```
