Church presentation software for Windows with a built-in, searchable Bible (KJV, 개역한글, 口語訳): songs, scripture, media, stage display and a phone remote. Native C++ / Qt 6, with GPU-accelerated output (Direct3D 11).

## Coming in the next version
- **Advanced Edit is rebuilt like ProPresenter's Edit view: every slide is its own canvas of objects.** A slide starts from its template; the first change gives it its own copy of the background, the words' box and the template's shapes, so each slide can be edited on its own.
- **A toolbar to build slides:** ＋ Text, **Shape** (rectangle, rounded rectangle, ellipse, line), **Media** (a picture on the slide, or the slide's background picture or video), **Template** (for this slide or all slides; the slide keeps the objects added on it), **Background** colour, and **＋ Slide**, Duplicate and Delete.
- **Every object can be picked, moved and restyled:** the Objects list shows everything on the slide front to back (with bring to front / send to back and show or hide), and the new **Shape** tab sets position, size, rotation, corners, opacity, fill, border and shadow.
- Fixed: a text box (or words) added over a picture or video slide turned the slide black with white letters. Like ProPresenter, the picture now stays and the text sits on top of it; a picture on a slide takes the place of the theme's own background, in Pillar and on the screens.

## What's new in 1.3.3
- **A format bar on the slide:** when you type in a text box on the slide (Advanced Edit), a bar above it sets the font, size, colour, bold, left/centre/right, top/middle/bottom, and bullets or numbers, without leaving the slide.
- **Settings ▸ Editing ▸ type and format text boxes on the slide:** hides the side text box; a new text box opens on the slide ready to type.
- **Text boxes: top, middle or bottom, and lists.** The Objects tab has an *Align* row (across, and up and down) and a *List* setting (• bullets or 1. 2. 3. numbers). New text boxes start at the top left, like a list.
- Fixed: after choosing *Skip for now* on an update, the Update button didn't come back when Pillar was opened again until it had reached the internet. It's there straight away now.

## What's new in 1.3.2
- **Type right on the slide** in Advanced Edit, like ProPresenter: double-click a text box (or the slide's own words) and type in place, in the slide's font, size and colour. Esc or clicking elsewhere finishes; the side panel stays in step.
- Fixed: in the installer, the Bible names on the Components page were cut off. The list now uses the full width, with the description underneath.

## What's new in 1.3.1
- **Mac: Syphon and Blackmagic outputs** (contributed by justin-small): when Pillar is built on a Mac it can share its output with Mac apps through Syphon (in OBS: a Syphon Client source) and send it to a Blackmagic DeckLink card. The release downloads are still for Windows.
- **Updates from inside Pillar:** Pillar checks for a new version when it starts. **Download and install** gets it, checks it, installs it and reopens Pillar, keeping all your songs, playlists, themes, settings and Bibles; **Skip for now** puts an **Update** button at the top of the window for later. Also in Help ▸ **Check for updates…** and Settings ▸ Updates. (This version has to be installed by hand once; after that Pillar updates itself.)
- **New clear buttons beside the live preview**, like ProPresenter: a column of icons to clear the message, the logo, the slide text and the media, each lit while something is showing, and a round ✕ that clears everything (Esc).
- **19 more free Bibles:** the ASV, Berean Standard Bible, Bible in Basic English, Darby, Douay-Rheims, Geneva Bible, Revised Version, Young's Literal, Literal Standard Version and Free Bible Version in English, and the Portuguese Tradução Brasileira, Latin Vulgate, Czech Kralická, Hungarian Károli, Finnish 1933/38, Serbian Daničić-Karadžić, Esperanto, Tagalog and Vietnamese Bibles. Tick them in the installer (*More Bibles*), or add or remove them at any time from Pillar: Bible panel ▸ translation list ▸ **Get more Bibles…**. A Bible's own book names can be typed (`Jan 3:16`).
- **Audience and Stage on/off buttons** under the live preview. Pillar also remembers which screens were on and turns them back on when it starts, and choosing a display in Screen Configuration turns that screen on.
- Fixed: switching to another program could show the desktop on the projector until something new was sent to it. The projector and stage screens now stay on top and put themselves back.
- Fixed: the projector screen could fail to appear on a second display that uses different Windows scaling (for example a 4K TV at 150% next to a monitor at 100%).
- **Text boxes over a slide**, like ProPresenter's objects: for a prayer list, type names into a box on top of the slide (Advanced Edit ▸ **＋ T Text box**, or right-click a slide ▸ **Add text box…**). Click a box to select it, drag to move it, drag a corner to resize it; set its font, size, colour and position, or put it on every slide.
- **Shape, box & objects…** in Advanced Edit now changes only the slide you're on, not the whole presentation (the wider choices are still in its list).
- **A default theme for each kind of item:** Settings ▸ **Default themes** picks one for songs, one for presentations & sermons and one for Bible verses, with a picture of each. The Bible panel has its own **Theme** button for verses.
- **Spanish Bible: Reina-Valera Antigua (1909)**, public domain, as an option in the installer (Components page) or from Get more Bibles…; references can be typed in Spanish (`Juan 3:16`, `Sal 23`), with or without accents, and word search ignores accents.
- **Online Bibles: ESV, NLT, Amplified and more**, with your church's own free key (Bible panel ▸ translation list ▸ Online Bibles). The ESV comes from Crossway; the NLT, Amplified, NASB, The Message, CEV, GNT and others from API.Bible, whose free plan includes up to 3 of them. Pillar fetches a chapter at a time and keeps no Bible text on the computer.
- Fixed: Advanced Edit was cut off and its slide picture too big on laptops with display scaling (150%).

## What's new in 1.3
- **Advanced Edit** (toolbar ✎ Edit, Ctrl+E, or right-click a slide), like ProPresenter's editor. Every slide of a song or presentation is shown with its words and style:
  - **Text:** font, size, weight, bold/italic/underline/strikethrough, colour, alignment, capitals, line and letter spacing, outline and shadow, for one slide or all slides, on top of the theme.
  - **Media:** a picture or video slide (or a slide's background) can be fit, filled or **stretched**, **scaled**, moved, rotated and flipped, with **blur, saturation, brightness, contrast, hue**, black & white, sepia and invert, and for videos **volume**, mute, speed and start/end points. These are kept per slide.
- **Share songs, presentations and themes with other Pillar users:** File ▸ Export… makes a `.pillarpack` file with their themes, pictures, videos and added fonts; File ▸ Import a Pillar file (or a double-click, or dragging it onto Pillar) brings it in, keeping both, replacing or skipping what's already there.
- **Installed fonts are found by themselves:** a font installed while Pillar is open (including one installed only for your user) shows up in Shape & Text's font list without restarting, and slides that use it are redrawn in it. **↻** next to the font list looks again; **＋** adds a font file to Pillar's own fonts folder without installing it. The editor says when a theme's font isn't on this computer.

## What's new in 1.2.1
- **Companion and Stream Deck** (File ▸ Companion and Stream Deck…), both ways:
  - **Stream Deck buttons for Pillar:** the Pillar module for Bitfocus Companion is included (in the `companion` folder, and as a separate download). It has actions for slides, song groups, playlists, Clear, Black and Logo, macros, timers, stage messages and screens. Buttons can show the live slide's words, the next slide, timers and macro names, coloured like Pillar's groups, and light up while live.
  - **Pillar presses Companion's buttons:** new macro actions press a Companion button or set a Companion variable, so a macro can switch cameras, move PTZ cameras or unmute microphones.
- **Run macro when shown:** right-click a slide to have a macro run each time that slide goes live (lights, Companion, timers, stage layouts). The slide shows a ⚡ mark.

## What's new in 1.2
- **Motion backgrounds keep going** when you go to the next slide and back, as in ProPresenter. This applies to a video on a slide, a video slide, or a video dropped onto a slide as its background. A video starts again only after it has finished or been cleared.
- **Groups, group colours and slide labels**, as in ProPresenter. Right-click a slide:
  - **Group ▸** puts it in Verse, Chorus, Bridge, Tag, … or a group you name.
  - **Group colour ▸** colours that group's captions.
  - **Slide label ▸** adds *Repeat*, *Key change*, *Softly* or your own note at the right of the slide's caption.
  - Every slide now shows the group it's in.
- **Import from ProPresenter** (File menu, Library ＋, or drag the files onto Pillar). Reads ProPresenter 7 `.pro` files, ProPresenter 6/5 `.pro6`/`.pro5` files and `.proBundle` bundles.
  - Brings across groups, slide words, notes, the arrangement, CCLI details, and the pictures and videos on slides.
  - Documents with only words become songs; ones with pictures or videos become presentations.

## What's new in 1.1.2
- **New Song** now works like New Presentation: it makes an *Untitled song* with one blank slide in the default theme, with nothing to fill in first. Right-click the slide ▸ **Edit slide…** (F2) to type the words; the editor shows the slide in its theme as you type.

## What's new in 1.1.1
- **New Presentation** makes an empty presentation straight away, ready for pictures, videos and scripture, instead of asking you to type it out.
- **New Song** makes a song with one blank slide and opens it in the slide editor, which now shows the slide in its theme as you type.
- **Rename…** for songs and presentations (right-click in the library).
- Fixed: AI upscaling could crash on Intel Xeon processors with AMX.
- Pillar now has its own home on GitHub (jaredmatthewsmall-alt/pillar); Help ▸ About ▸ Licences links there when the licence files aren't next to Pillar.exe.

## What's new in 1.1
- **AI upscaling for pictures and videos:** right-click media ▸ **✨ Upscale with AI…** makes a larger, sharper copy (fit the projector, 2× or 4×) in the background, and can switch your playlists over to it. It runs on Intel NPUs, Intel graphics and the processor (OpenVINO), on NVIDIA, AMD and other DirectX 12 graphics cards (DirectML), and on AMD Ryzen AI NPUs when AMD's Ryzen AI Software is installed.
- **NDI output** for OBS, vMix and other NDI receivers, with an optional transparent background for lyrics over cameras.
- **Spout output** to share the live picture with OBS, Resolume and other programs on the same computer through the graphics card.
- **Blackmagic DeckLink / UltraStudio output** over SDI or HDMI, with fill and key for ATEM and other vision mixers.
- **Dante audio** through Dante Virtual Soundcard: play media sound out to Dante, and route Dante inputs to other outputs.
- **QLC+ lighting:** macros can start lighting scenes, press virtual console buttons and set DMX channels.

## Download
- **Pillar-Setup-….exe**: the installer. It installs for your Windows user (no administrator needed), adds Desktop and Start-menu shortcuts, and makes `.pillar` playlists open in Pillar.
- **Pillar-Portable-….zip**: no installing. Unzip it anywhere (for example a USB stick) and run `Pillar.exe`.

The program isn't code-signed yet. Windows SmartScreen may say it "protected your PC": click **More info → Run anyway**.

## Requirements
Windows 10 (1809 or later) or Windows 11, 64-bit, and any Direct3D 11 graphics. 8 GB of memory and recent integrated or dedicated graphics are recommended for video backgrounds and several screens.

## Licences
Pillar is released under the MIT licence. It ships Qt (LGPL-3.0) and FFmpeg (LGPL-2.1) as separate, unmodified, replaceable DLLs, and, for AI upscaling, Intel's OpenVINO runtime (Apache-2.0), Microsoft's ONNX Runtime (MIT) and DirectML, and the Real-ESRGAN model (BSD-3-Clause). The notices and full licence texts are in the `licenses` folder next to `Pillar.exe` (Help ▸ About Pillar ▸ Licences).

This build was made and tested automatically by GitHub Actions: build, unit tests, and an end-to-end self-test of the packaged program on Direct3D 11.
