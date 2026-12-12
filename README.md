# Hangul Pen — learn Korean with the S Pen

An Android app for learning Korean, designed for the **Samsung Galaxy Tab S10 Ultra** (14.6", 2960×1848) and its S Pen.
It also runs on any Android 10+ tablet or phone, and works with a finger if no stylus is present.

## Features

| Section | What it does |
|---|---|
| **Home** | Daily streak, progress stats, S Pen tips |
| **Hangul** | All 40 letters (consonants, double consonants, vowels, compound vowels) with names, sounds, tips, example words and audio |
| **Write** | Handwriting practice on Korean practice paper (십자 grid). Stroke-order numbers and animation for every letter, tracing guides you can hide, and your writing is **checked by on-device handwriting recognition**. Includes letters, syllables and words |
| **Build** | Syllable builder: pick consonant + vowel + final consonant (받침) and see/hear the block, with layout and pronunciation rules |
| **Cards** | 136 vocabulary words in 10 categories with spaced repetition (Again/Good/Easy). "Write" mode: see the English, write the Korean with the S Pen |
| **Quiz** | Meaning → Write, Listen → Write (dictation) and Read → Choose rounds |
| **Verses** | The **whole Bible** in Korean (개역한글, 1961) + English (KJV), both public domain. Search by reference (`요 3:16`, `John 3:16`, `행 2:38-40`, `시편 23편`) or by word (`사랑`, `shepherd`), or browse book → chapter. Select verses and **Save & learn**. Each verse: read & listen, **필사** copy-writing with the S Pen, and **Memorize** (write the missing words). Create your own **themes**, move any verse between themes, and add/remove **key words** |
| **Notes** | Handwritten notes on ruled pages with the S Pen (pressure, palm rejection, 4 ink colours, multiple pages). **Eraser** next to undo: *Whole stroke* or *Precise* (erases only what you rub over), in three sizes; the S Pen side button uses the chosen eraser. Autosaved, plus a **Save** button with a saved indicator, and **Export** a page as an image (Gallery › Pictures/Hangul Pen) or the whole note as a PDF (Downloads/Hangul Pen). **Import** from Samsung Notes: share a note as PDF/Text to Hangul Pen (or pick a PDF, picture, .txt or .docx file). PDF pages and pictures become pages you can write on (finger-drag to scroll), and Convert to text reads their printed or handwritten text. **Convert to text** reads the page line by line (Korean or English, on-device) into an editable text box you can copy, share or listen to |
| **Backup & restore** | On Home: **Back up now** saves notes (ink, text, imported pages), verse library, themes, key words, streak and flashcard progress to one .zip (save it to Google Drive). **Restore…** replaces the app's data with a backup and restarts — use it to move to a new install or the Google Play version |

## S Pen support

- **Pressure-sensitive ink**: line width follows S Pen pressure
- **Low latency**: unbuffered input dispatch, and every intermediate (historical) pen sample is used
- **Palm rejection**: once the S Pen is detected, finger and palm touches are ignored. Toggle "S Pen only" to allow fingers. System palm-cancel events discard the stroke
- **Side button = eraser**: hold the S Pen button while touching to erase whole strokes (a red ring shows the eraser)
- **Handwriting recognition**: Google ML Kit Digital Ink, Korean model; ~20 MB, downloaded once, then fully offline
- **Grading strictness** (Write screen or Quiz menu): Relaxed / Standard / Strict. Standard checks stroke count, order and direction for letters, wants one syllable per box, and only gives the ✓ for writing from memory (guide hidden)

## Install on the tablet

**Option A: prebuilt APK.** Copy `HangulPen.apk` to the tablet (USB, Quick Share or Google Drive), open it in *My Files*, and allow "Install unknown apps" when asked.
Or use adb with USB debugging on:

```bash
adb install -r HangulPen.apk
```

**Option B: build it yourself.** Open this folder in Android Studio (Ladybug or newer), then Run, or:

```bash
./gradlew assembleRelease   # → app/build/outputs/apk/release/app-release.apk
```

Notes:
- Connect to the internet the first time so the Korean handwriting model can download.
- Audio uses the system text-to-speech. Samsung TTS includes Korean; if it's missing, the Home screen offers to install it.
- The release build is signed with the Android **debug** key, which is fine for personal sideloading. Use your own keystore before publishing to an app store.

## Project layout

```
app/src/main/java/com/hangulpen/
  ink/InkView.kt                 S Pen canvas: pressure, palm rejection, eraser button, stroke-order animation
  ink/HandwritingRecognizer.kt   ML Kit Korean handwriting recognition
  data/Hangul.kt                 Alphabet data + Unicode syllable compose/decompose
  data/StrokeData.kt             Stroke-order paths for every jamo
  data/Vocabulary.kt             Word list (Revised Romanization)
  data/BibleText.kt              Full-Bible search + reference parsing (BibleBooks.kt: 66 books, Korean/English names & abbreviations)
  data/VerseLibrary.kt           Your saved passages, custom themes and key words
  assets/bible.tsv.gz            개역한글 + KJV, generated from public-domain texts
  data/Verses.kt                 Bible verses (generated from public-domain 개역한글 + KJV texts)
  data/NotesStore.kt             Notes: text + handwriting pages, one JSON file per note
  ink/LineGrouper.kt             Splits a handwritten page into lines for text conversion
  data/Progress.kt               Spaced repetition, streak, stats
  speech/Speaker.kt              Korean TTS
  ui/                            Jetpack Compose screens (adaptive: navigation rail on tablets)
app/src/test/.../ScreenshotTest.kt   Robolectric tests: renders screens at Tab S10 Ultra size and simulates S Pen strokes
```
