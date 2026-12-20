# Pillar (C++ / Qt 6)

Church presentation software for Windows with a built-in, searchable Bible (KJV, 개역한글, 口語訳). You run it from a control window on your laptop, and the slides show full-screen on the projector or TV, with a separate stage display and a phone remote.

This is a **native C++17 / Qt 6 rewrite** of the original Electron (JavaScript) version. Every window is native Qt widgets: the control window, slide renderer, Bible search, playlists, Shape & Text editor, theme browser, media inspector, screen configuration, stage display and stage-layout editor, and the phone-remote server. It reads and writes the same `%APPDATA%\Pillar\library.json`, so an existing library, playlists, themes and imported Bibles carry straight over.

## Installing

Download the installer or the portable zip from the repository's **Releases** page.

- **Installer:** run `Pillar-Setup-2.0.0.exe`. It installs Pillar for your Windows user (no administrator needed) and creates **Desktop** and **Start menu** shortcuts with the Pillar icon. It makes `.pillar` playlists and `.pillarpack` files open in Pillar, and adds an uninstaller under Settings ▸ Apps. The installer runs in English, Korean or Japanese.
- **Portable:** unzip `Pillar-Portable-2.0.0.zip` anywhere (for example a USB stick) and run `Pillar.exe`. The first time it opens, it offers to add Desktop and Start-menu shortcuts. You can also do this from **File ▸ Create Desktop & Start Menu Shortcuts**. If you move the folder, the shortcuts are updated the next time you open it.
- Windows SmartScreen may warn that the app is unsigned. Click **More info → Run anyway**.
- **Updates:** Pillar checks its GitHub releases when it starts (and twice a day while it stays open). When there's a newer version it shows what's new with **Download and install**, which downloads the installer, checks it against the file on GitHub, installs it quietly and opens the new Pillar; your songs, playlists, themes, settings and Bibles are kept. **Skip for now** closes the window and puts a yellow **Update** button at the top of Pillar until you're ready. Check by hand with **Help ▸ Check for updates…**, and turn the automatic check off in Settings ▸ Updates. A portable copy opens the release page instead.
- Upgrading from PulpitShow: your songs, playlists, settings and imported Bibles are copied over automatically the first time Pillar opens.

## Building from source

### Windows (MSVC)
You need:
- **Visual Studio 2022** with the *Desktop development with C++* workload. It includes CMake and Ninja.
- **Qt 6.7 or newer** for MSVC 2022 64-bit, with the **Qt Multimedia** and **Qt Shader Tools** modules. Qt 6.8 LTS is recommended. (Qt Quick comes with every Qt install.) Without Shader Tools, or with Qt 6.4–6.6, Pillar still builds but draws everything on the CPU.
- Optional: **NSIS 3** to build the installer.
- Optional, for AI upscaling: **OpenVINO** (`pip install openvino`, which includes the C++ runtime and CMake files) and, for video upscaling, FFmpeg 7.1 development files (headers and import libraries; the "shared" build from [gyan.dev](https://www.gyan.dev/ffmpeg/builds/) works). Only the headers and import libraries are used: Pillar runs on Qt's own FFmpeg DLLs. For other graphics cards (NVIDIA, AMD) Pillar uses **ONNX Runtime with DirectML**: put `onnxruntime.dll`, `onnxruntime_providers_shared.dll` (NuGet package *Microsoft.ML.OnnxRuntime.DirectML*) and `DirectML.dll` (*Microsoft.AI.DirectML*) in one folder. Add `-OpenVINODir <site-packages>\openvino\cmake -FFmpegDir <folder with include and lib> -OnnxRuntimeDir <that folder>` to the build script, and `-RequireAI` to stop if it can't be included. `.github/workflows/windows.yml` shows the downloads.

From a *x64 Native Tools Command Prompt for VS 2022*:
```
powershell -ExecutionPolicy Bypass -File packaging\build-windows.ps1 -QtDir C:\Qt\6.8.1\msvc2022_64
```
The script configures and builds, then runs the tests. Next it installs into `dist\Pillar` and runs `windeployqt` to add the Qt DLLs, plugins, QML modules and VC++ runtime. Add `-RequireGpu` to make the build stop if the GPU drawing can't be included. Last, it makes `dist\Pillar-Setup-1.3.1.exe` with `packaging\installer.nsi` (skipped if NSIS is not installed).

To build by hand (or open the folder in Visual Studio or Qt Creator, which read `CMakeLists.txt` directly):
```
cmake -S . -B build -G Ninja -DCMAKE_BUILD_TYPE=Release -DCMAKE_PREFIX_PATH=C:\Qt\6.8.1\msvc2022_64
cmake --build build
ctest --test-dir build
build\Pillar.exe
```
While developing, the program finds the Bibles in the source tree's `bibles` folder. A build also copies them next to `Pillar.exe`.

`.github/workflows/windows.yml` does the same build on GitHub Actions. It then runs the end-to-end self-test on the packaged program with Direct3D 11. The runner has no graphics card, so Windows' software adapter stands in. It uploads the installer, the portable folder and the self-test report and screenshots as build artifacts.

### Linux / macOS (for development)
The code is portable Qt. On Ubuntu 24.04:
```
sudo apt install build-essential cmake ninja-build qt6-base-dev qt6-multimedia-dev libqt6svg6-dev   # Qt 6.4: CPU drawing only
cmake -S . -B build -G Ninja && cmake --build build && ctest --test-dir build
QT_MEDIA_BACKEND=ffmpeg ./build/Pillar
```
For the GPU drawing on Linux, use Qt 6.7 or newer from the Qt installer (or conda-forge's `qt6-main` and `qt6-multimedia`). If video playback crashes or shows nothing on Linux, set `QT_MEDIA_BACKEND=ffmpeg`. Qt's GStreamer backend needs a full set of GStreamer plugins. Windows always uses Qt's FFmpeg backend. Desktop and Start-menu shortcuts are a Windows-only feature.

### Options and tests
- CMake options:
  - `-DPILLAR_BUILD_APP=OFF` builds only the core and slide-drawing libraries and the tests (needs only Qt Core and Gui).
  - `-DPILLAR_BUILD_TESTS=OFF` skips the tests.
  - `-DPILLAR_GPU=OFF` leaves out the GPU drawing.
  - `-DPILLAR_REQUIRE_GPU=ON` stops the build if the GPU drawing can't be included.
  - `-DPILLAR_DECKLINK=OFF` leaves out the Blackmagic output. On Windows it needs MIDL from the Windows SDK, which is on the PATH in a Visual Studio developer prompt. `-DPILLAR_REQUIRE_DECKLINK=ON` stops the build if it can't be included. The NDI output is always built, because it only needs headers. `-DPILLAR_SPOUT=OFF` leaves out the Spout output (Windows only); `-DPILLAR_SYPHON=OFF` leaves out the Syphon output (macOS only).
  - `-DPILLAR_AI=OFF` leaves out AI upscaling. It is built when OpenVINO is found (`-DOpenVINO_DIR=<site-packages>/openvino/cmake`). `-DPILLAR_ONNXRUNTIME=OFF` leaves out the ONNX Runtime engine (DirectML and AMD NPUs); it needs no library to build, because onnxruntime is loaded when it's used (`PILLAR_ONNXRUNTIME_LIB` points at another copy, for example `libonnxruntime.so` for testing on Linux). Video upscaling also needs FFmpeg's libavformat, libavcodec, libavutil and libswscale: through pkg-config on Linux, or `-DPILLAR_FFMPEG_DIR=<folder>` (with `include/` and `lib/`) on Windows. `-DPILLAR_REQUIRE_AI=ON` stops the build if either is missing.
- `ctest` runs `test_reference` (the Bible reference parser in English, Korean and Japanese, against the built-in Bibles) and `test_core` (the starter library, song parsing and arrangements, copyright lines, verse splitting, stage timers, translations and themes).
- `render_samples <folder>` writes sample slides as PNGs, one for each theme, text effect and language.
- **End-to-end self-test:** set `PILLAR_SELFTEST_DIR` to an empty folder and `PILLAR_DATA_DIR` to a throw-away data folder, then start Pillar. It drives the real UI on its own, saves screenshots and writes `report.txt`, then quits.
  - It covers songs, playlists, Bible reference and word search, the audience window, Black/Clear, media, the theme browser and editor, timers, macros, the stage display, screens and the media inspector.
  - It also checks the phone remote's HTTP API: PIN check, state, Bible command and preview picture.
  - It checks the NDI, Spout, Syphon and Blackmagic outputs. On Windows a Spout receiver reads the output back and compares it with what was sent; on macOS it checks that Syphon publishes frames.
  - It checks audio routing (channel picking, media sound sent to a Dante device, and an input route passing sound) and the QLC+ connection (a macro starts and stops a function, presses a button and sets a DMX channel, each read back from QLC+). Without sound devices or QLC+, it checks that each says what's missing. To test with QLC+, run `qlcplus --web --operate` first; `PILLAR_SELFTEST_QLC_PORT` picks another port.
  - It checks the NDI and Blackmagic outputs in more detail. Without the NDI Runtime or a card, it checks that each output says what's missing. On Linux the build makes stand-ins for both (`build/fakes`), so the outputs can be tested in full: run with `PILLAR_NDI_LIB=build/fakes/libndi.so LD_LIBRARY_PATH=build/fakes`. The self-test then checks frame size and rate, that the NDI picture matches the projector, and that the transparent output keeps the words but not the background. Set `FAKE_NDI_REPORT` / `FAKE_DECKLINK_REPORT` to a file to see what the stand-ins received: frames, format, keyer, and any frame played out of order.
  - It checks AI upscaling: the model runs (on `PILLAR_SELFTEST_UPSCALE_DEVICE`, default automatic), the result is four times larger, true to the original and sharper than plain enlarging, without seams between tiles. It upscales a picture from the media bin and a short video (frame count and sound kept) through the right-click flow, and checks that cancelling removes the half-made file. When ONNX Runtime is there, it checks that DirectML (on Windows' software adapter on a build server) and ONNX Runtime on the processor, with both the float model and the AMD NPU's INT8 model, give the same picture as OpenVINO.
  - With GPU drawing on, it checks that the projector is drawn by the GPU. It also compares the GPU's picture with the CPU renderer's picture of the same moment: a picture, colour filters with zoom/move/rotate/flip, blur, and slide text over media. It saves each pair as `20-gpu-vs-cpu-*.png`. Set `PILLAR_SELFTEST_VIDEO` to a short video with a still picture to compare video frames too.
  ```
  set PILLAR_DATA_DIR=%TEMP%\pillar-test
  set PILLAR_SELFTEST_DIR=%TEMP%\pillar-selftest
  build\Pillar.exe
  ```

## Using it

The control window is laid out like ProPresenter:

- **Left:** your **Playlists** (one per service, such as `2026-12-13`), the **items** in the selected playlist, and **Media** folders.
- **Middle:** the slides of the open item as thumbnails. Click one to show it. The **Size** slider changes the thumbnail size.
- **Bottom drawer:** **Media**, **Bible** and **Songs** tabs. The toolbar buttons open the same tabs.
- **Right:** the live output, video playback controls, Black / Logo, the **clear** icons beside the live picture (message, logo, slide text, media; each lights up while something is showing) with a round ✕ that clears everything, and the stage display tools.

1. Plug in the projector or TV and set Windows to **Extend** these displays (Win+P).
2. Click **▶ Show** in the toolbar (or press F5), or **○ Audience Off** under the live preview. The output opens full-screen on the second screen. **○ Stage Off** next to it does the same for the stage screens. Pillar remembers which were on and turns them back on next time it starts (when their displays are connected and none would cover the Pillar controls). Choosing a display for a screen in Screen Configuration also turns that screen on.
3. **Bible:** type a reference in the Bible drawer, such as `John 3:16`, `jn 3 16`, `1 cor 13:4-7`, `ps 23`, `rom 8:38-9:1` or `jude 24`, and press **Enter** to show it live. Type words to search instead (`faith hope`, or `"still waters"` for an exact phrase). Click a verse to show it, or shift-click to show a range together.
4. **Songs:** open the Songs drawer, then click a song to see its slides. A blank line in the lyrics starts a new slide, and a line like `[Chorus]` labels the slide.
5. **Text:** the **Aa Text** button makes text or announcement slides and adds them to the playlist.
6. **Media:** add images and videos to folders, then click one to show it. Each folder is set to show its media either **full screen** (which clears the slide text, for announcements and countdowns) or as a **background** behind slide text, which loops.
7. **Playlists:** click **＋ Add to playlist** on anything you open. Drag items to reorder them, and double-click a playlist to rename it. Use ⤓ / ⤒ to save a playlist to a `.pillar` file or open one.
8. **Right-click a slide** to show it, edit it (**F2** edits the live slide), insert a slide after it, duplicate or delete it, edit the whole song, or open its Shape & Text style. Changes save into the song or text item. Bible slides can be restyled but not reworded.
9. **Drag image or video files** from File Explorer onto the Media drawer to add them to the open folder, or onto a media folder on the left to add them there. Dropping a `.pillar` file opens that playlist.
10. **Media Inspector (⚙):** right-click any image or video, or click ⚙ on it or on the live media bar. It changes the file everywhere it's used; to change it on one slide only, use **Advanced Edit** (21l).
    - **Size:** fit, fill, stretch or actual size; zoom, position, rotation, flip, opacity and the screen colour behind it.
    - **Color:** brightness, contrast, saturation, hue, blur, black & white, sepia, invert, plus quick presets such as Dim (for text).
    - **Video & Audio:** mute, volume, speed, start and end points, and when it ends (stay on the last frame, loop, or clear).
    - Changes apply live without restarting the video. The live media bar also has quick mute and volume controls.
11. Arrow keys step through slides and carry on into the next playlist item.
12. **Text Cut Out:** in Shape & Text ▸ Text, choose **Text Cut Out** from the text fill menu. The letters are punched out of the shape's fill, so the background or video shows through them.
13. **More text fills** (Edit ▸ Text ▸ fill menu): **Text Invert** and **Text Blur** (only the letters invert or blur what's behind), **Background Invert** and **Background Blur** (the box inverts or blurs what's behind, the letters stay clear), with a Blur amount slider; and **Text Fade (opacity)**: the text starts fully solid and fades to the opacity you pick, in the direction you pick.
13b. **Objects (layers):** the Objects list in Shape & Text holds the slide text plus any extra **Text**, **Shape** and **Image** objects (＋T, ＋▭, ＋🖼).
    - Click an object in the list or on the canvas to edit it with the same Shape and Text tools.
    - ▲ ▼ change the stacking order (top of the list is in front), ⧉ duplicates, 🗑 deletes, 👁 hides. Double-click a name to rename it.
    - Objects follow the style's scope (every slide, this song, or this playlist item). Tick **Only on this slide** to keep one on a single slide.
14. **Continuous playlist (☰ Continuous, under the slides):** every song and item in the playlist appears in one scrolling list, each under its own title bar. Scroll with the mouse wheel to move between songs; the one you scroll to becomes the open item. The next arrow on a song's last slide carries on into the next item. Click ☰ Continuous again to show one item at a time.
15. **Library & presentations:** the Library (top left) holds **Songs** plus presentation libraries such as **Sermons** and **Announcements**. Presentations are saved separately from songs and are ready to reuse.
    - **＋** next to Library: New Presentation (Ctrl+N), New Song, New Library, New Playlist. The **＋** above the playlist items makes a new presentation straight into the playlist.
    - **New Presentation** makes an empty *Untitled presentation* with one blank slide and opens it: drag pictures or videos from the media bin onto it, or pick verses in the Bible and click **＋ Add to current presentation**. The first one you add takes the blank slide's place. Right-click it in the library ▸ **Rename…** to name it; **Edit…** still opens all its text at once.
    - **New Song** works like New Presentation: it makes an *Untitled song* with one blank slide (Verse 1) in the default theme, and nothing pops up. Right-click the slide ▸ *Edit slide…* (F2) to type its words; the editor shows the slide in its theme as you type. Add more slides with right-click ▸ *Insert slide after*, or type the whole song with **Edit…**; right-click ▸ **Rename…** names it.
    - Click a library to see what's in it. Hover a row and click ＋ to add it to the playlist, or drag it onto a playlist. Drag a presentation onto another library to move it. Double-click a library to rename it.
    - Write a presentation like a song: a blank line starts a new slide, and any `[Label]` line names a group (for example `[Point 1]`).
16. **Toolbar (like ProPresenter):** Search (Ctrl+K), Text, Theme, Show, Edit (shape, text and objects for the open item), Reflow (edit all its words), Bible (opens scripture at the top of the slide area, Ctrl+F), and More (media bin, songs, stage display, screens, settings, language).
17. **Resize the layout:** drag the edges between panels (the left and right columns, the media bin, the Bible panel and the lists on the left). The neighbouring panels resize with them. Pillar remembers the widths of the left and right columns; More ▸ Reset panel sizes puts them back.
18. **Group colours:** slide captions are coloured by group, like ProPresenter (Verse blue, Chorus red, Bridge purple, Pre-Chorus orange, Intro and Outro green).
19. **Themes (toolbar ▸ Theme), like ProPresenter:** a theme is a collection of layouts such as Title, Main Point, Scripture, Quote, Lyrics and Lower 3rd. Starter themes: Pillar Navy, Black, White, and a **Lyric Styles** folder (Black Box, White Box, Lines, Cut Out, Navy & Gold).
    - **Click a layout** to use it on the open song, presentation or Bible passage. **Right-click** to use it on one slide only, make it the default for songs, Bible or presentations, edit, rename, duplicate or delete it.
    - **Defaults by type:** the bar at the top sets the default theme for Songs, Bible and Presentations separately. The same choice, with a picture of each theme, is in **Settings ▸ Default themes** (Songs, Presentations & sermons, Bible verses) and, for verses, in the Bible panel's **Theme** button (as in ProPresenter's Bible slide options). Every song then starts in the songs' theme, every presentation and sermon in theirs, and Bible verses in their own, unless one is given a theme of its own.
    - **＋** makes a new theme, or a new layout inside a theme. Double-click a layout to edit it with the full Shape & Text editor, including objects (backgrounds, bars, logos).
    - Right-click a slide ▸ **Theme for this slide…** to give one slide its own layout, such as a title slide in a sermon.
    - Which look wins: a look made for one slide (Shape & Text ▸ This slide only), then a layout picked for one slide, then a custom style for the item, then a layout applied to the item, then the default for its type, then the default theme.
20. **Clear groups:** right-click a slide or a picture/video ▸ **Clear when shown…** to clear slide text, media, messages, the logo, everything, or a clear group when it goes live (a ⊘ marks the slide). Make clear groups (for example Media & Messages) with ✎ under Clear; each group also gets its own button there.
21. **Media in presentations:** drag a picture or video from the media bin onto a presentation's slides. It's added after the slide you drop it on. A media slide with words on it plays the media behind the words.
21a. **Drag a background onto a slide:** drag a picture or motion background from the media bin onto any song, presentation or Bible slide. It plays behind the words when that slide goes live (🎞 marks the slide; right-click ▸ Remove background). In a presentation, dropping on a slide's right edge or on empty space adds a new media slide instead.
21b. **Scripture in presentations:** right-click a presentation slide ▸ **Insert scripture after…**, pick verses in the Bible panel (click a verse, Shift-click for a range) and click **＋ Add to current presentation**. You can also open a presentation, then the Bible, and use the same button. Each verse slide keeps its reference.
21c. **Right-click any slide** (including picture and video slides) to edit, insert, duplicate or **delete** it.
21d. **Bible panel (toolbar ▸ Bible), laid out like ProPresenter:** it takes over the slide area.
    - **Top row:** type a reference in the reference box and press Enter. Its **▾** lists your recent references. The **Search** box next to it finds words.
    - **Second row:** the translation (its last entry imports another one), **Verse** (verses per slide, *Split long verses* and verse numbers) and **Reference** (where the reference goes, or hide it).
    - The verses fill the panel as slide thumbnails in the Bible theme: click one to show it, Shift-click for a range. **‹ Verse / Verse ›** at the bottom right step through them.
    - **＋ Add to current presentation** puts the selected verses into the presentation you have open (or last had open). Its **▾** chooses another presentation, starts a new one, or adds the passage to the playlist.
21f. **Custom stage layouts (Stage tab ▸ Layouts…, or More ▸ Stage layouts…):** design your own stage display like ProPresenter. Add objects (Current/Next Slide Text, Current/Next Slide picture, Slide Notes, Clock, Stage Timer, Stage Message, Slide Title, your own Text), drag to move, drag a corner to resize, arrow keys nudge. Set size, colour, alignment, label, fill and border per object, and a background per layout. Text shrinks to fit its box. Pick a custom layout (★) for any stage screen, in macros or from the phone remote, or click **Use on all stage screens**.
21g. **Logo button → any slide:** Settings ▸ *Logo button shows* ▸ *A slide*, then pick the slide (e.g. a church logo slide in a presentation). The Logo button (L or F12) shows it, and pressing it again goes back to what was showing.
21h. **Songs:** *Arrangement* in the song editor sets the order groups are sung (e.g. `V1, C, V2, C, B, C`; short forms V/C/B/PC/T/I/O). *Copyright* and *CCLI Song #* add a copyright line (Settings ▸ Song copyright line: first, last, every slide or none; plus your CCLI License #). **⤓ Import** in the Songs tab (or Library ＋) brings in ChordPro (.cho/.chordpro) or text files; chords are removed and sections kept. ProPresenter files are imported too (see *Importing from ProPresenter*).
21i. **Bible:** Enter opens and highlights a reference without showing it; click a verse slide to go live. *Split long verses* spreads long verses over more slides, breaking at a full stop or comma.
21j. **Slides:** right-click ▸ *Disable slide* so Next/Previous skip it. Type a slide number to jump to it.
21j2. **Motion backgrounds:** a video on a slide (or dropped onto it as its background) keeps playing when you go to another slide and come back to it; it starts again only after it has finished or been cleared.
21j3. **Slide macros:** right-click a slide ▸ **⚡ Run macro when shown** runs a macro each time that slide is shown (lights, Companion buttons, timers, stage layouts). See *Companion and Stream Deck*.
21l. **Advanced Edit (toolbar ✎ Edit, Ctrl+E, or right-click a slide ▸ Advanced edit…)**, built like ProPresenter's Edit view: a toolbar across the top, the open song or presentation's slides down the left, the selected slide large in the middle, and on the right the **Text**, **Media**, **Objects** and **Shape** inspectors:
    - **Text:** the slide's words, and its **font** (↻ finds newly installed fonts), **size**, weight, **B / I / U / S**, colour, alignment (left, centre, right, justify; top, middle, bottom), capitals, scaling, line and letter spacing, outline and shadow. *Style changes apply to* **This slide** or **All slides**. A change to all slides wins over one slide's own. Changes are laid over the slide's theme, so switching themes keeps them; **Reset text to the theme** removes them.
    - **Media:** for a picture or video on the slide, or the slide's background: **Fit, Fill, Stretch** or actual size, zoom, position, rotation, flip and opacity; **brightness, contrast, saturation, hue, blur**, black & white, sepia and invert, with quick presets; and for videos **mute, volume**, speed, start and end points and what happens at the end. These settings are for that slide only, so the same video can be dimmed on one slide and full brightness on another. The media bin's *Media properties* still changes a file everywhere. **Choose background…** puts a picture or video behind a slide.
    - **Every slide is its own canvas, as in ProPresenter.** A slide starts from its template (its theme): the background, bars, logo and the box for its words. The first time you change something on it (add an object, move or restyle one), the slide keeps its own copy of all of them, and from then on it's edited on its own. The **toolbar** adds things to the slide: **＋ T Text** (a text box, ready to type in), **Shape ▾** (rectangle, rounded rectangle, ellipse or line) and **Media ▾** (a picture on the slide, or the slide's background picture or video).
    - **Objects:** every object on the slide is listed, front to back: the template's shapes, **Slide text** (the slide's own words) and the text boxes, shapes and pictures added on it. Click an object on the slide to pick it, drag it to move it, drag a corner to resize it, arrow keys nudge it (Shift for bigger steps), Delete removes it; ⤒ ▲ ▼ ⤓ bring it to the front, forward, backward or to the back; **Show** hides or shows it. A whole-slide background is picked from the list, so clicks reach what's on it. **Put this on every slide** copies the picked object to the rest. Text boxes (for example the names on a prayer list) set their font, size, colour, bold, alignment and • bullets or 1. 2. 3. numbers here.
    - **Typing on the slide:** **double-click a text box (or the slide's words) to type right on the slide**, in its own font, size and colour (Esc or a click elsewhere finishes). While you type in a box, a **format bar** above it sets the font, size, colour, bold, left/centre/right, top/middle/bottom and lists. New boxes start at the top left with no fill, so they sit on whatever is behind them. **Settings ▸ Editing ▸ type and format text boxes on the slide** hides the side text box, so a new box opens on the slide ready to type.
    - **Shape:** the picked object's position and size, rotation, corner rounding, opacity, padding, **fill** (colour and opacity), **border** (colour and width) and **shadow**; for a shape, rectangle, ellipse or line; for a picture, the file and Fit, Fill or Stretch. The slide text's own box is set here too.
    - **Building slides:** **＋ Slide** adds an empty slide after this one; **Duplicate** and **Delete** copy or remove it (its objects go with it, and the slides after it keep theirs). **Template ▾** puts a theme on **this slide** or **all slides**: the slide takes the template's look and keeps the objects added on it (as ProPresenter keeps a slide's own text when a theme is applied). It also opens the full theme editor for this slide. **Background…** sets the slide's background colour.
    - Objects are drawn on the screens exactly as in the editor, also over a picture or video slide (the picture takes the place of the theme's background) and on a slide with no words. Changes show straight away on the slide thumbnails and, if the item is live, on the screens (video settings change without restarting the video).
21m. **Share with other Pillar users:** **File ▸ Export songs, presentations and themes…** (or right-click a song, presentation or theme ▸ **Export…**) saves a `.pillarpack` file. Tick what to share. The file also carries the themes they use, the pictures and videos they show, and fonts you added to Pillar or installed for your user only, so they look the same on the other computer (fonts that came with Windows aren't included). The other person opens it with **File ▸ Import a Pillar file**, the ⤓ button in the theme browser, a double-click (installed copies), or by dragging it onto Pillar. They tick what to bring in and choose what happens when something is already in their library: **Keep both** (adds a copy), **Replace mine** or **Skip it**. Its pictures, videos and fonts are kept in `%APPDATA%\Pillar\imported`.
21n. **Online Bibles: the ESV, the NLT, the Amplified and more, with your own free key.** These translations are under copyright, so they can't come with Pillar, but their publishers give churches free keys. Open the translation list in the Bible panel ▸ **Online Bibles (ESV, NLT …)…**:
    - **ESV:** sign in at [api.esv.org](https://api.esv.org/account/create-application/), choose *Create an API application*, paste its key and click **Test key**. Crossway's terms: non-commercial use, each passage marked “ESV” (Pillar adds it after the reference, so leave the reference showing), keep the key to yourself, and don't give ESV text to AI tools.
    - **NLT, Amplified, NASB, The Message, CEV, GNT …:** these come from [API.Bible](https://api.bible/) (American Bible Society). Its free Starter plan lets a church or ministry that doesn't sell anything pick up to 3 of them (under *Plan ▸ Edit Bible Licenses*). Paste the key from your API.Bible dashboard, click **Show my Bibles** and tick the ones to show. Tyndale's own NLT service closes on 1 January 2027 and sends people to API.Bible, so that's where Pillar gets the NLT.
    - They appear in the translation list marked *online*. Type a reference as usual: Pillar fetches that chapter (it takes a moment the first time) and the verses work like any other Bible's. Word search needs a translation on this computer.
    - Pillar keeps at most 500 verses in memory and saves no Bible text on the computer (Crossway's limit; for the ESV also never more than half of a book, so Jude, Philemon, Obadiah and 2–3 John come in parts). Under the verses it shows the credit the publisher asks for, and each API.Bible chapter is counted by API.Bible's fair-use report (with anonymous ids only). The keys are kept in `%APPDATA%\Pillar\online-bibles.json`, not in the library, exported files or the remote.
21k. **Groups and slide labels** (right-click a song's or presentation's slide, as in ProPresenter):
    - **Group ▸** puts that one slide in Verse 1–4, Pre-Chorus, Chorus, Bridge, Tag, Intro, Outro, Ending, Interlude, Instrumental, or a group you name (*New group…*, remembered for next time). *No group* joins it to the group before. In a song with an arrangement, the arrangement follows the change; a slide in the middle of a group can't be moved on its own there (use Reflow).
    - **Group colour ▸** picks the colour of that group's caption, from a palette or any colour. It applies to the group's name in every song; *Default colour* goes back to Pillar's (Verse blue, Chorus red, …).
    - **Slide label ▸** adds a note such as *Repeat*, *Repeat ×2*, *Key change*, *Softly* or *Build* (or your own) at the right of the slide's caption, beside its group. It's saved in the song as an `@label Repeat` line and isn't shown on the screens.
    - Every slide's caption shows the group it's in.
21e. **Preview screen:** click **Audience ▾** under the Live preview to switch it between what the audience sees and what the stage display shows.
22. **Media bin size:** use the Size slider at the right of the media bin's bar.
23. **Pillar Remote (phone app):** click **Remote** in the toolbar and tick **Allow phones to control Pillar**. In the PillarRemote app tap **Find** (or type the address shown) and enter the PIN.
    - The phone can change slides, open playlist items and songs, go to Bible references or search words, play media, run macros and timers, send stage messages, switch stage layouts, turn screens on or off, and use Black, Logo and Clear. It also shows the live picture.
    - Same Wi-Fi only. When Windows asks about the firewall the first time, allow Pillar on **Private networks**. Five wrong PINs lock that phone out for a minute; **New PIN** disconnects everyone.
    - Technical: HTTP on port 1789 (changeable) and UDP 1790 for Find; `/api/state`, `/api/events`, `/api/cmd`, `/api/preview.jpg` with an `X-PIN` header.
24. **Default theme:** the Shape & Text editor, like ProPresenter's.
   - **Shape:** position, size (with aspect lock), rotation, opacity, corner radius, padding, fill, stroke, shadow, feathering, background blur and visibility. You can also drag and resize the box on the canvas.
   - **Text:** font (lists your installed fonts: see *Fonts*), weight, size, bold, italic, underline and strikethrough, capitalization, text colour, gradient or image fill, scaling, horizontal and vertical alignment, line and letter spacing, stroke, shadow, and where the scripture reference goes.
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
- **Macros:** coloured one-click buttons that run a list of actions: change stage layouts (all screens or one), start, stop or reset timers, choose the stage timer, show or hide a message, clear, black, logo, turn screens on or off, or change the lights in QLC+. Ready-made macros include Stage Display – Vocals, Band / Video, Current + Next, Teaching Countdown, Wrap Up and End of service.

### Korean and Japanese
- **Interface language:** choose **File ▸ Language ▸ English / 한국어 / 日本語**. The whole interface switches straight away, including menus, buttons, editors, timers, macros, messages and the stage display labels and clock, and the choice is remembered. Your own content (song lyrics, playlist names, Bible text) is never changed.
- Built-in Bibles: **KJV**, **개역한글 (1961)** and **口語訳 (1955)**. More free translations can be added when installing (Components page ▸ *More Bibles*; run Setup again to add or remove them) or at any time from Pillar (Bible panel ▸ translation list ▸ **Get more Bibles…**: tick the ones you want and click *Install*, untick one to remove it). The portable zip has all of them. They are:
  - **English:** American Standard Version (1901), Berean Standard Bible, Bible in Basic English, Darby (1890), Douay-Rheims (1899), Geneva Bible (1599), Revised Version (1885), Young's Literal Translation, Literal Standard Version and Free Bible Version.
  - **Other languages:** Spanish **Reina-Valera Antigua (1909)**, Portuguese Tradução Brasileira (1917), Latin Vulgate, Czech Bible kralická, Hungarian Károli, Finnish 1933/38, Serbian Daničić-Karadžić, Esperanto (1926), Tagalog Ang Biblia (1905) and Vietnamese (1925).
  - All are public domain, except the Literal Standard Version and the Free Bible Version (CC BY-SA 4.0), whose credit Pillar shows under the verses. They come from [thiagobodruk/bible](https://github.com/thiagobodruk/bible), tidied for the screen. That collection also has the ESV, NIV, NLT, NASB, CSB, NKJV and others, which are under copyright and not included (the ESV, NLT and others can be read online with a free key, 21n).
  - References can be typed with the open Bible's own book names (`Jan 3:16` in Czech, `Johannes 3:16` in Finnish), and in Spanish (`Juan 3:16`, `Sal 23`, `Hch 2:38`) with or without accents. Word search ignores accents (`jehova pastor`).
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

## Fonts
The font list in **Shape & Text ▸ Text** (used by themes, layouts and a slide's own style) shows every font on the computer, and Pillar keeps looking:
- **Fonts installed while Pillar is open** appear by themselves a moment later, with a note saying which. That includes fonts installed *for this user only* (Windows' "Install" without "for all users"), which some programs don't see until you sign out.
- **↻** next to the font list looks again straight away.
- **＋** adds a font file (`.ttf`, `.otf`, `.ttc`, `.otc`) without installing it in Windows: Pillar copies it into its own **fonts** folder (`%APPDATA%\Pillar\fonts`) and loads it every time it starts. Use this for a font that should go with a portable copy, or when you can't install fonts on the computer.
- If a theme names a font this computer doesn't have (it came from another computer), the editor says so. Pillar draws the slide in a similar font until that font is installed or added, then redraws the slides and the live screen in it.

## Adding other translations
Click **＋** next to the translation picker and choose a JSON file. Two formats are accepted:
- `[{ "name": "Genesis", "chapters": [["verse 1", "verse 2", ...], ...] }, ...]` (or wrapped as `{ "id", "name", "books": [...] }`)
- A flat list: `[{ "book_name": "Genesis", "chapter": 1, "verse": 1, "text": "..." }, ...]` (or `{ "verses": [...] }`)

Only import translations you're licensed to use. KJV, WEB, ASV, YLT, 개역한글 and 口語訳 are public domain. 개역개정, 新改訳 and 新共同訳 are copyrighted. NIV, ESV and NKJV are copyrighted.

### Making a release
1. Set the new version in `CMakeLists.txt` (`project(Pillar VERSION x.y.z …)`), in the version lines of `resources/pillar.rc`, and in `companion-module/package.json`.
2. Commit, then either push a tag named after it (`git tag vx.y.z && git push origin vx.y.z`), or on GitHub open **Actions ▸ Windows build ▸ Run workflow**, pick the branch, tick **Publish a GitHub Release** and click **Run workflow**.
3. The Windows workflow builds and tests the program and runs the Direct3D self-test. If all of that passes, it publishes a GitHub Release with `Pillar-Setup-x.y.z.exe`, `Pillar-Portable-x.y.z.zip` and the Companion module `companion-module-pillar-x.y.z.tgz`. If the tag and the two version numbers don't match, or a release with that version already exists, it stops before publishing.

## Licences
Pillar is released under the MIT licence (`LICENSE`). Releases ship Qt (LGPL-3.0) and FFmpeg (LGPL-2.1) as separate, unmodified DLLs that can be replaced. The NDI output is built with the NDI SDK's headers (MIT). Windows/Linux use the DeckLink SDK's interface files (Boost licence); macOS uses interface headers and the dispatch source from Blackmagic's Mac SDK, with the licence notices included. No Blackmagic runtime library or driver is shipped. The Spout output is built from the Spout SDK's sources (BSD-2-Clause), and macOS Syphon output from Syphon Framework sources (BSD-style licence). AI upscaling ships Intel's OpenVINO runtime (Apache-2.0), Microsoft's ONNX Runtime (MIT) and DirectML (redistributable under Microsoft's licence), and the Real-ESRGAN model (BSD-3-Clause). The Pillar module for Companion is MIT too; its package includes Bitfocus's `@companion-module/base` library (MIT). The ProPresenter importer uses the field numbers from the community description of ProPresenter 7's format (greyshirtguy/ProPresenter7-Proto, MIT). The build puts the notices (`THIRD-PARTY-NOTICES.txt`) and full licence texts in a `licenses` folder next to the application, and Help ▸ About Pillar ▸ Licences opens it. The Windows build script also records the exact FFmpeg DLLs it shipped, and the licence they report, in `licenses\ffmpeg-build.txt`. It refuses to package an FFmpeg that isn't an LGPL build.

## NDI, Spout, Syphon and Blackmagic outputs (OBS, vMix, Resolume, ATEM, …)
**File ▸ NDI, Spout, Syphon and Blackmagic outputs…** (also under More, and in Screen Configuration) sends what's live on the main projector to other video gear. Each output draws its own picture off screen at its own size, so it doesn't depend on a projector being connected. Add as many as you need.

- **NDI** sends the output over your network. You set its name (receivers list it as `COMPUTER (name)`), size (720p, 1080p, 4K or portrait) and frame rate.
  - **Transparent background** sends only the words, with real transparency, to lay them over cameras. Black then fades to transparent.
  - **OBS:** install the [DistroAV](https://github.com/DistroAV/DistroAV) plugin, then add a source ▸ **NDI Source** and pick Pillar. OBS keeps the transparency. vMix, TriCaster, Wirecast and NDI Studio Monitor work the same way.
  - Needs the free **NDI Runtime** (or **NDI Tools**) from [ndi.video](https://ndi.video/tools/) on the computer running Pillar. Pillar finds it through the `NDI_RUNTIME_DIR_V6` / `_V5` variables that the installer sets. Without it, the output says what to install.
- **Spout** (Windows) shares the output with programs on the same computer through the graphics card: no delay, no network, and no extra install for Pillar. Set its name, size, frame rate and transparent background as for NDI.
  - **OBS:** install the [Spout2 plugin](https://github.com/Off-World-Live/obs-spout2-plugin), then add a source ▸ **Spout2 Capture** and pick the name. Resolume, TouchDesigner, MadMapper and other Spout programs read it the same way, transparency included.
- **Syphon** (macOS) shares the output with local apps. Set its server name, size, frame rate and transparency; in OBS, add a **Syphon Client** source and choose Pillar's server name.
- **Blackmagic** plays out of a DeckLink or UltraStudio device over SDI or HDMI, in any of the card's video modes (the list comes from the card, interlaced modes included). The card's own clock times the frames.
  - **Fill and key** sends the picture on one connector and its shape on the next, for the downstream keyer on an ATEM or another vision mixer. Set that keyer to *pre-multiplied*. **Key over the card's own input** uses the card's internal keyer. Pillar only offers what the card supports.
  - Needs **Blackmagic Desktop Video** (the card's driver) installed.
- The dialog shows each output's state (receivers watching, playing, or what's missing) and a preview of the frame it last sent. A transparent background shows as a checkerboard.
- Sound isn't sent over NDI, Spout or to the card. To get Pillar's sound to a mixer or stream, use **Audio and Dante** (below) or the computer's sound output.

## Audio and Dante
**File ▸ Audio and Dante…** (also under More) routes sound. Dante works through **Dante Virtual Soundcard** (DVS) or a Dante adapter such as an AVIO, which Windows shows as ordinary sound devices. Pillar marks them ◆ and lists them first. Pillar doesn't need the Dante SDK or a licence of its own; DVS needs its own licence from Audinate.

- **Media sound to Dante:** *Play through* picks the device that videos, songs and sound cues play on. Choose a DVS transmit device, then route those channels to the desk in Dante Controller. Media sound plays on the device's first two channels. If the device disappears (DVS stopped), Pillar plays on the system's default and finds the DVS device again when it comes back.
- **Sound in from Dante:** each *input route* takes a channel pair of an input (for example the desk's mix on Dante receive channels 3–4, or one channel as mono) and plays it out of a channel pair of an output: side-room speakers, a recording computer, an overflow room, or back onto Dante. Each route has its own level and a meter. Routes run at the input's sample rate with about 20–80 ms of delay, and drop audio rather than fall further behind.
- **Dante Virtual Soundcard set-up:** the dialog shows which Dante devices it found, the settings that matter, and buttons to open Dante Controller, DVS and the Windows sound settings:
  1. Run DVS in **WDM** mode (not ASIO); Pillar uses Windows sound devices.
  2. Choose the channel count in DVS (2–64 each way). Windows then lists devices like *DVS Transmit 1-2* and *DVS Receive 1-2*.
  3. Run everything at **48 kHz**, like the Dante network, including each DVS device's format in Windows Sound settings.
  4. Patch channels in **Dante Controller**.
  5. Use wired gigabit networking, and raise the DVS latency if you hear clicks.

## Lighting (QLC+)
**File ▸ Lighting (QLC+)…** connects to [QLC+](https://www.qlcplus.org), the free lighting program, through its web interface, so macros can change the lights.

- In QLC+, turn on web access: start it with `qlcplus --web` (add `--operate` to open in Operate mode, which buttons and sliders need). On Windows, put `--web --operate` at the end of the shortcut's Target, after the closing quote. QLC+ then listens on port 9999.
- In Pillar, tick **Connect to QLC+** and enter the lighting computer's address (`127.0.0.1` if it's the same computer). A user name and password are only needed if QLC+ runs with `--web-auth`. Pillar reconnects on its own if QLC+ is restarted.
- The dialog lists QLC+'s functions (scenes, chasers, shows, …) and virtual console widgets. You can try each one, and **＋ Macro** makes a macro from it.
- Macro actions (in the macro editor, alongside the stage actions):
  - **Lights (QLC+): function** — start, stop, or toggle a function.
  - **Lights (QLC+): virtual console** — press a button, hold it down or let it go; set a slider (0–255); move a cue list to the next or previous cue, play or stop.
  - **Lights (QLC+): DMX channel** — set a channel by its absolute address (universe 2 starts at 513) to a value.
- So one macro can switch the stage display to *Teaching*, start the sermon timer and bring up the sermon lights.

## Companion and Stream Deck
**File ▸ Companion and Stream Deck…** connects Pillar and [Bitfocus Companion](https://bitfocus.io/companion), which turns a Stream Deck, a tablet or an X-keys into buttons. It works both ways.

**Stream Deck buttons for Pillar.** The Pillar module for Companion talks to Pillar Remote, the same way as the phone app.
1. Turn on Pillar Remote: the dialog's **Turn on Pillar Remote** button, or **Remote ▸ Allow phones to control Pillar**.
2. In Companion, open **Modules ▸ Import module package** and choose `companion-module-pillar-x.y.z.tgz`. The installer puts it in the `companion` folder next to `Pillar.exe` (**Show module file** opens it), and each release also has it as a separate download.
3. In Companion, add a **Pillar** connection with the address, port (1789) and PIN the dialog shows. Use `127.0.0.1` when Companion runs on the same computer.
4. Drag buttons from Companion's **Presets** onto the Stream Deck.

What the module offers:
- **Actions:**
  - Slides: next, previous, first and last slide, go to slide *n*, go to a group (*Chorus*, or its 2nd time).
  - Clearing: Clear all, Clear media, Clear slide words, Black and Logo (each as a toggle, on or off).
  - Playlists and songs: open playlist item *n*, next and previous item, choose a playlist, open a song.
  - Macros: run one by name, or by its place in the Macros panel.
  - Timers: start, stop, reset, or show on stage.
  - Stage: show or hide a stage message, set a stage layout, turn audience or stage screens on or off.
  - Video play/pause or restart, and show a Bible passage.
- **Feedbacks:**
  - Black, Logo, Clear text and media live.
  - A slide, group or playlist item is live.
  - A timer is running, over time or on stage.
  - Stage message on, screens on, connected.
  - **Slide group colour**, **Group colour** and **Macro colour** colour a button as Pillar does, and turn it red while it's live.
- **Variables:** what's open, the live and next slide's words and group, the slide number and count, the playlist item, timers (name and time), macro names, and `slide_1_text` to `slide_32_text`.
- **Presets:** Next/Previous, Clear and Black buttons, 32 slide buttons with the words on them coloured by group, the usual song groups, 12 playlist items, 12 macros, 4 timers, stage and screen buttons, and info buttons (live slide, next slide, title, stage timer, connection).

The module is in `companion-module/` (JavaScript). `npm test` runs its tests, and `npx companion-module-build` makes the package. It needs Companion 3 or later.

**Pillar presses Companion's buttons.** Macros get two more actions:
- **Companion: button** presses, holds, lets go of or turns a button by its page/row/column (as Companion shows it: `1/0/0` is page 1's top-left button), or moves it to a step.
- **Companion: set custom variable** sets one of Companion's custom variables. `{title}`, `{group}`, `{slide}` and `{text}` in the value become what's live.

A macro can also run on its own whenever a slide is shown: right-click the slide ▸ **⚡ Run macro when shown**. The slide gets a ⚡ mark. So going to the sermon slide can switch cameras, move a PTZ camera, unmute the pastor's microphone and change the lights, through Companion and QLC+.

In the dialog, enter the Companion computer's address and port (8000 unless you changed it), then click **Test connection**. Companion's **Settings ▸ Protocols ▸ HTTP Remote Control** must be on (it is unless someone turned it off). **Press** tries a button, and **＋ Macro** makes a macro that presses it.

## Hardware acceleration
The live views are drawn by the graphics card. These are the projector and stage windows, the Live preview and the Media Inspector preview. On Windows this uses **Direct3D 11** through Qt Quick, Qt's own GPU scene graph. It plays the role WPFDXInterop plays for WPF programs. On other systems Qt picks Vulkan, Metal or OpenGL.
- **Video:** decoded by Qt Multimedia's FFmpeg backend, with hardware decoding (D3D11VA/DXVA on Windows) when the graphics driver offers it. Each decoded frame goes to every live view as is, and the GPU converts it to RGB. Before, the CPU converted every frame to a picture and composited it again for each view. That copy is now made only when something asks for a still picture: the phone remote's preview, twice a second.
- **Compositing:** the GPU does the background, media layer, slide text and cross-fades, and the Black fade. It also does the Media Inspector's fit/zoom/position/rotation/flip/opacity, the colour filters (one colour matrix in a shader) and the blur (a two-pass Gaussian shader). It uses the same maths as the CPU renderer, and the self-test checks that the two pictures match.
- **Slide text** is still laid out and drawn with QPainter, once per slide, then shown as a texture. It is not redrawn every frame.
- **Text effects that look behind the text** (Text Invert/Blur, Background Invert/Blur) need the finished picture underneath. While a slide with one of these effects is showing, that view composites on the CPU, as before.
- **Turning it off:** Settings ▸ *Hardware acceleration* shows what is in use (for example "Direct3D 11 · NVIDIA GeForce RTX 3060"). A change applies the next time Pillar starts. `PILLAR_GPU=0` (or `1`) overrides the setting for one run. `QSG_RHI_BACKEND=d3d12`, `vulkan` or `opengl` picks another graphics API. If the graphics device can't be used, or fails while running, the affected views go back to CPU drawing on their own.
- **Video decoding device:** Qt's `QT_FFMPEG_DECODING_HW_DEVICE_TYPES` environment variable (for example `d3d11va` or `cuda`) chooses or limits the hardware decoders.

## AI upscaling (pictures and videos)
Right-click a picture or video in the media bin, or a media item in a playlist, and choose **✨ Upscale with AI…** to make a larger, sharper copy, for example of an old 720p announcement slide or a low-resolution photo shown on a 4K projector.

- **New size:** *Fit the projector* (enlarges up to your main projector's size), **2×** or **4×**. The dialog shows the size it will make and where it saves it.
- **Run on:** the **NPU**, the **graphics** or the **processor**; *Automatic* picks the first in that order. The NPU leaves the graphics free for the projectors; a graphics card with its own memory (such as an RTX 4070) is the fastest for video. The choice is remembered.
  - **Intel:** Core Ultra NPUs (AI Boost), Arc and Iris Xe graphics and the processor run through Intel's **OpenVINO**.
  - **NVIDIA and AMD graphics** (and any other DirectX 12 card) run through Microsoft's **ONNX Runtime with DirectML**. A laptop with two graphics chips lists both, the dedicated one first.
  - **AMD Ryzen AI NPUs** (Ryzen 7040/8040 series such as the Ryzen 9 8945HS, Ryzen AI 300 and later) run through AMD's **Ryzen AI Software**, which isn't part of Pillar: install it and AMD's NPU driver from [AMD's Ryzen AI page](https://ryzenai.docs.amd.com), then restart Pillar, and *NPU — AMD Ryzen AI NPU* appears. Pillar finds it through the `RYZEN_AI_INSTALLATION_PATH` variable its installer sets (`PILLAR_RYZENAI_DIR` can point straight at the folder with its `onnxruntime.dll`). The NPU runs an INT8 version of the model, which is very close to the full one but can show faint banding in smooth gradients. Until then, the dialog says what to install. *AMD NPU support hasn't been tried on real hardware yet.*
- The copy is saved next to the original as `name (4K).jpg`, `name (1080p).mp4` and so on, or in the data folder's `Upscaled media` if that folder can't be written to. The original is never changed. With **Use the new copy…** ticked, Pillar switches the media bin and playlists over to the copy when it's done. Right-click it later for **Use the original** / **Use the upscaled copy**.
- Upscaling runs in the background, one job at a time, at low priority; the **Upscaling** window shows progress and time left and can cancel. The first run on a device prepares the model (up to a minute); after that it's cached in the data folder (`ai-cache`).
- **Videos** are upscaled frame by frame, so they take much longer than pictures: on a processor, minutes for a short clip at 1080p, and far more at 4K. The sound is copied as is. The new video is H.264 in MP4 (MKV if the sound can't go in MP4), made with the computer's hardware encoder (Intel Quick Sync, Windows Media Foundation, NVIDIA or AMD) when there is one.
- **The model** is Real-ESRGAN's *realesr-general-x4v3* (BSD-3-Clause), built for real photos and video. OpenVINO, ONNX Runtime and DirectML ship with Pillar. It works best on photos, video and graphics; it can make text look painted if it's very small. `tools/make_upscale_model.py` converts the published model to OpenVINO's format (no PyTorch needed) and checks it against a reference; with `--onnx` it also makes the ONNX models (float for DirectML, and INT8 with power-of-two scales, made with AMD Quark, for Ryzen AI NPUs) and checks them too.
- **Requirements:** any 64-bit Windows PC works (on the processor). Intel NPUs need Intel's NPU driver; graphics need a recent driver (DirectX 12 for NVIDIA and AMD cards); AMD NPUs need Ryzen AI Software (above).
- Not handled yet: a video's rotation flag (phone videos filmed upright) and HDR videos are upscaled as stored.

## Importing from ProPresenter
**File ▸ Import from ProPresenter…** (also under Library ＋) reads ProPresenter's own files. You can also drag them onto Pillar's window.

- **ProPresenter 7 and later:** `.pro` files, from ProPresenter for Windows or Mac. The same `.pro` name is used by ChordPro; Pillar tells them apart by what's inside.
- **ProPresenter 6 and 5:** `.pro6` and `.pro5` files, including the Windows version's text.
- **Bundles:** `.proBundle` files (a document with its pictures and videos). The media is unpacked into `ProPresenter media` in Pillar's data folder.

What comes across:
- Each group (Verse 1, Chorus, …) with its slides' words.
- Slide notes, as stage notes.
- The chosen arrangement.
- CCLI author, copyright and song number.
- Pictures and videos on slides.

A document with only words becomes a **song**. One with pictures or videos becomes a **presentation**: it goes in the open library, or in a new *ProPresenter* library.

Media is looked for where the document says it is. If it isn't there, Pillar looks for a file of the same name next to the document, in its `Media` folder, and in `Documents\ProPresenter\Media`. Pictures or videos that can't be found are left out, the words are kept, and Pillar says how many were missing.

Pillar doesn't copy ProPresenter's look: slides use your Pillar theme. In ProPresenter 7, export documents with **File ▸ Export ▸ ProPresenter** (or as a bundle, to include the media). ProPresenter 7's library also holds its documents as `.pro` files under `Documents\ProPresenter\Libraries`. ProPresenter 6's are in `Documents\ProPresenter6`.

## Where your data lives
Songs, playlists, themes and settings are stored in `%APPDATA%\Pillar\library.json` (`~/.local/share/Pillar` on Linux), in the same format as the Electron version. Imported Bibles are stored in `%APPDATA%\Pillar\bibles\`. Set `PILLAR_DATA_DIR` to use a different folder.

## Project layout
```
CMakeLists.txt
src/main.cpp            start-up, single instance (a second launch hands its .pillar file to the first)
src/core/               no windows: data store + migration, Bible loading/search, reference parser,
                        slides from songs/text/scripture, themes, stage timers, translations (en/ko/ja),
                        ProPresenter importer (.pro/.pro6/.proBundle) with its own unzip,
                        font finder (reads font files' names, watches the font folders),
                        .pillarpack sharing (export, import, merge) with its own zip writer
src/render/             slide renderer (1920×1080, auto-fit text, text effects, objects), image filters,
                        media playback layer, live slide view with fades, thumbnail cache
src/render/gpu/         hardware-accelerated live views: Qt Quick scene (Scene.qml), colour-matrix and
                        blur shaders, the C++ side that feeds it (GpuScene), the on/off switch (Gpu)
src/output/             audience windows, stage display + custom layouts, screen/display manager,
                        NDI, Spout, Syphon and Blackmagic DeckLink outputs
src/ai/                 AI upscaling: tiled model runner (Upscaler) on OpenVINO or ONNX Runtime (OrtUpscale:
                        DirectML, AMD Ryzen AI), video decode/upscale/
                        encode with FFmpeg (VideoUpscale), background job queue (UpscaleJobs)
src/audio/              sound routing: media sound device, input routes (Dante Virtual Soundcard)
src/remote/             phone remote: HTTP + server-sent events on 1789, UDP discovery on 1790;
                        QLC+ client (WebSocket to QLC+'s web interface); Companion client (HTTP)
src/ui/                 control window (split by area: _Library, _Bible, _Live, _Stage, _Remote),
                        dialogs, Shape & Text editor, theme browser, media inspector, screens,
                        stage-layout editor, shortcuts, self-test
companion-module/       the Pillar module for Bitfocus Companion (JavaScript, with its tests)
bibles/                 KJV.json, KRV.json (개역한글), JA1955.json (口語訳)
resources/              icon, logo, Windows resource file, translations (i18n.json)
resources/models/       AI upscaling model (Real-ESRGAN realesr-general-x4v3): OpenVINO IR (FP16), ONNX (float;
                        INT8 for AMD NPUs) + licence
tools/                  make_upscale_model.py (converts the upscaling model)
third_party/nlohmann/   JSON library (single header, MIT)
third_party/ndi/        NDI SDK headers (MIT); the NDI Runtime is loaded at run time
tests/data/propresenter/ sample ProPresenter 7/6 files and a bundle, made for the tests
third_party/decklink/   Blackmagic DeckLink SDK 12.0 interface files (Boost licence)
blackmagic/Mac/include/ Blackmagic macOS SDK interface headers and dispatch source (license in headers)
third_party/spout/      Spout SDK SpoutDX sources (BSD-2-Clause), built on Windows only
third_party/syphon/     Syphon Framework sources (BSD-style licence), built on macOS only
third_party/onnxruntime/ ONNX Runtime C API headers (MIT); onnxruntime itself is loaded at run time
packaging/              build-windows.ps1, installer.nsi (+ the original Electron installer script for reference),
                        release-notes.md, licenses/ (third-party notices and licence texts)
LICENSE                 MIT licence for Pillar
tests/                  test_reference, test_core, render_samples, and stand-ins for the NDI runtime
                        and Blackmagic's driver (fake_ndi, fake_decklink) for testing the outputs
```

## Differences from the Electron version
The C++ version has the same features and the same data. Known differences:
- The Media Inspector's preview is always muted. The sound plays only on the live output.
- The stage-layout editor has no arrow-key nudge or Delete-key shortcut. Use the inspector fields and the delete button.
- Only the widths of the left and right columns are remembered between runs. Double-clicking a panel edge does not reset it.
- Symbols on buttons (🔍 📖 ⏱ …) use the system's emoji font, so they look a little different from the Electron version.
- The portable build is a zip of the program folder rather than a single self-extracting `.exe`.
