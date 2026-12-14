# Nihongo Pen — learn Japanese with the S Pen

An Android app for learning Japanese (hiragana, katakana and kanji), designed for the **Samsung Galaxy Tab S10 Ultra** (14.6", 2960×1848) and its S Pen.
It also runs on any Android 10+ tablet or phone, and works with a finger if no stylus is present.
It is the Japanese sibling of Hangul Pen (Korean), built from the same code.

## Features

| Section | What it does |
|---|---|
| **Home** | Daily streak, progress stats (hiragana, katakana, N5 kanji, all kanji written; verses copied), S Pen tips |
| **Kana** | Every **hiragana** and **katakana**: the 46 basic kana, voiced (゛/゜), small kana and the 33 yōon combinations (きゃ, シュ…). Each has its romaji, audio, an example word, a writing tip, the kanji it came from, and a link to its twin in the other script |
| **Kanji** | **2,230 kanji** sorted by JLPT level (N5 → N1). Each has its meanings, on'yomi and kun'yomi (tap to hear), stroke count, school grade and example words. Search by kanji, English meaning, kana or romaji |
| **Write** | Handwriting practice on genkō-yōshi-style practice paper (十字 grid). Stroke-order numbers and animation for **every kana and kanji** (KanjiVG), tracing guides you can hide, and your writing is **checked by on-device Japanese handwriting recognition** plus a stroke count, order, direction and shape check. Sets: hiragana, katakana, kanji N5–N1, words |
| **Build** | Kana builder: pick a kana from the 50-sound (gojūon) table, add ゛/゜, small ゃゅょ, a small っ or a long ー, and see and hear the result with notes on each rule |
| **Cards** | 120 vocabulary words in 9 categories with spaced repetition (Again/Good/Easy). "Write" mode: see the English and write the Japanese with the S Pen, in kana or (with "Answer with kanji") in kanji |
| **Quiz** | Meaning → Write, Listen → Write (dictation), Read → Choose, **Kanji → meaning** and **Reading** (kanji word → kana) rounds |
| **Verses** | The **whole Bible** in Japanese (口語訳, 1955) + English (KJV), both public domain. Search by reference (`ヨハネ 3:16`, `ヨハ3:16`, `ヨハネによる福音書3章16節`, `John 3:16`, `詩篇23篇`) or by word (`愛`, `shepherd`), or browse book → chapter. Select verses and **Save & learn**. Each verse: read & listen phrase by phrase, **筆写** copy-writing with the S Pen, and **暗唱** memorizing (write the missing phrases). Create your own **themes**, move any verse between themes, and add/remove **key words** |
| **Songs** | Worship songs to sing and study. **主の息吹 — Breath of the Lord (Dry Bones)**, based on Ezekiel 37. **Lyrics**: every line in Japanese with Hepburn romaji, an optional kana reading and the English; tap a line, a section or "Listen to all" (with a Slow option). **Words**: the important words with romaji, an English "sounds like" guide and meaning, plus audio and a Write button; they're also a flashcard category. **Chorus beats**: the chorus and final declaration broken into beats to hear one at a time. **Pronunciation**: the five vowels and singing notes (R, は = wa, を = o, 聖霊 sung いぶき). **7-day plan** with a checkbox per day. Each section (verses, choruses, bridges) opens like a verse for tap-to-hear, **筆写** copy-writing and memorizing. Speech reads 主 as しゅ and 御声 as みこえ (Bible verses too) |
| **Notes** | Handwritten notes on ruled pages with the S Pen (pressure, palm rejection, 4 ink colours, multiple pages). **Eraser** next to undo: *Whole stroke* or *Precise*, in three sizes; the S Pen side button uses the chosen eraser. Autosaved, plus **Save** and **Export** a page as an image (Gallery › Pictures/Nihongo Pen) or the whole note as a PDF (Downloads/Nihongo Pen). **Import** from Samsung Notes: share a note as PDF/Text to Nihongo Pen (or pick a PDF, picture, .txt or .docx file). **Convert to text** reads the page line by line (Japanese or English, on-device) into an editable text box you can copy, share or listen to |
| **Backup & restore** | On Home: **Back up now** saves notes, verse library, themes, key words, streak and flashcard progress to one .zip (save it to Google Drive). **Restore…** replaces the app's data with a backup and restarts |

## S Pen support

- **Pressure-sensitive ink**: line width follows S Pen pressure
- **Low latency**: unbuffered input dispatch, and every intermediate (historical) pen sample is used
- **Palm rejection**: once the S Pen is detected, finger and palm touches are ignored. Toggle "S Pen only" to allow fingers. System palm-cancel events discard the stroke
- **Side button = eraser**: hold the S Pen button while touching to erase whole strokes (a red ring shows the eraser)
- **Handwriting recognition**: Google ML Kit Digital Ink, Japanese model; ~20 MB, downloaded once, then fully offline
- **Grading strictness** (Write screen or Quiz menu): Relaxed / Standard / Strict. Standard checks stroke count, order, direction and shape for each kana or kanji, wants one character per box, and only gives the ✓ for writing from memory (guide hidden)

## Install on the tablet

**Option A: prebuilt APK.** Copy `NihongoPen.apk` to the tablet (USB, Quick Share or Google Drive), open it in *My Files*, and allow "Install unknown apps" when asked.
Or use adb with USB debugging on:

```bash
adb install -r NihongoPen.apk
```

**Option B: build it yourself.** Open this folder in Android Studio (Ladybug or newer), then Run, or:

```bash
./gradlew assembleRelease   # → app/build/outputs/apk/release/app-release.apk
```

Notes:
- Connect to the internet the first time so the Japanese handwriting model can download.
- Audio uses the system text-to-speech. Samsung TTS includes Japanese; if it's missing, the Home screen offers to install it.
- The release build is signed with the Android **debug** key, which is fine for personal sideloading. Use your own keystore before publishing to an app store.

## Project layout

```
app/src/main/java/com/nihongopen/
  ink/InkView.kt                 S Pen canvas: pressure, palm rejection, eraser button, stroke-order animation
  ink/HandwritingRecognizer.kt   ML Kit Japanese handwriting recognition
  ink/WritingChecker.kt          Stroke count / order / direction / shape grading
  data/Kana.kt                   Hiragana + katakana tables, romaji (Hepburn), script conversion, ゛/゜ and yōon helpers
  data/KanjiDict.kt              Kanji dictionary (loaded from assets/kanji.dat)
  data/StrokeData.kt             Stroke-order paths (loaded from assets/strokes.dat)
  data/JaText.kt                 Splits Japanese sentences into short writable phrases
  data/Vocabulary.kt             Word list (kanji, kana, romaji, English)
  data/BibleText.kt              Full-Bible search + reference parsing (BibleBooks.kt: 66 books, Japanese/English names & abbreviations)
  data/VerseLibrary.kt           Your saved passages, custom themes and key words
  data/Verses.kt                 34 built-in verses (generated from 口語訳 + KJV)
  data/Songs.kt                  Worship songs: lyrics, kana readings, English, key words
  data/NotesStore.kt             Notes: text + handwriting pages, one JSON file per note
  ink/LineGrouper.kt             Splits a handwritten page into lines for text conversion
  data/Progress.kt               Spaced repetition, streak, stats
  speech/Speaker.kt              Japanese TTS
  ui/                            Jetpack Compose screens (adaptive: navigation rail on tablets)
app/src/main/assets/
  strokes.dat                    Stroke paths for 2,411 characters (gzipped)
  kanji.dat                      Kanji dictionary (gzipped)
  bible.dat                      口語訳 + KJV (gzipped)
tools/gen/                       Python generators for the assets and Verses.kt
tools/checker-test/              Plain-JVM test project (see NOTES.md)
```

## Credits and licences

- Stroke orders: **KanjiVG** © Ulrich Apel, CC BY-SA 3.0 (kanjivg.tagaini.net).
- Kanji meanings, readings and levels: **KANJIDIC2**, and example words: **JMdict**, both © the Electronic Dictionary Research and Development Group, CC BY-SA 4.0 (via davidluzgouveia/kanji-data and jmdict-simplified). JLPT levels are from Jonathan Waller's lists, as included in kanji-data.
- Bible: **口語訳聖書** (1955, public domain in Japan) and the **King James Version**, via nehemiaharchives/bbl.

The generated asset files `strokes.dat` and `kanji.dat` are derived works under the same CC BY-SA licences.
