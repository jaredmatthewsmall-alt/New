# Nihongo Pen: build, test and asset notes

Notes for anyone (human or Claude session) working on this project. It was ported from Hangul Pen (the Korean version, branch `hangulpen-source`).

## Toolchain

| Piece | Version |
|---|---|
| Android Gradle Plugin | 8.7.3 |
| Kotlin (with the Compose compiler plugin) | 2.0.21 |
| Compose BOM | 2024.12.01 (Material 3, material-icons-extended) |
| Gradle wrapper | 8.14.3 (`./gradlew`) |
| compileSdk / targetSdk / minSdk | 35 / 35 / 29 |
| JVM target | 17. Built here with OpenJDK 21 |

Release builds use R8 (`minifyEnabled` + `shrinkResources`), `abiFilters arm64-v8a`, and are **signed with the debug key** (see `app/build.gradle.kts`). That's fine for sideloading. Add a real release `signingConfig` before publishing.

## Building the APK in a cloud session

1. Network: the environment must allow **`dl.google.com`** (Android SDK + Google Maven). It was added to the environment's allowed hosts. Maven Central, the Gradle plugin portal and `services.gradle.org` are allowed by default.
2. Install the Android SDK command-line tools into `/home/user/android-sdk`:

   ```bash
   mkdir -p /home/user/android-sdk/cmdline-tools && cd /home/user/android-sdk/cmdline-tools
   curl -sSLo tools.zip https://dl.google.com/android/repository/commandlinetools-linux-11076708_latest.zip
   unzip -q tools.zip && mv cmdline-tools latest && rm tools.zip
   export ANDROID_HOME=/home/user/android-sdk
   yes | $ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager --licenses >/dev/null
   $ANDROID_HOME/cmdline-tools/latest/bin/sdkmanager "platforms;android-35" "build-tools;35.0.0" "platform-tools"
   ```

   (Installed here: platforms `android-35`, build-tools `34.0.0` and `35.0.0`, platform-tools.)
3. Point the project at the SDK (this file is git-ignored):

   ```bash
   echo "sdk.dir=/home/user/android-sdk" > local.properties
   ```

4. Build. Use `--no-daemon`, because the Gradle daemon was unreliable in the container:

   ```bash
   ./gradlew assembleRelease --console=plain --no-daemon
   # output: app/build/outputs/apk/release/app-release.apk (~19 MB)
   ```

   `./gradlew compileDebugUnitTestKotlin --no-daemon` also checks that the Robolectric test sources compile.

## Running tests

- `app/src/test/` contains pure-Kotlin unit tests plus a Robolectric/Roborazzi `ScreenshotTest`.
- **Robolectric can't run in the cloud container.** Its large `android-all` jars on Maven Central redirect to `gcp.mirrors.maven.org`, which the proxy blocks. Don't try to work around that with alternate mirrors.
- The pure tests run in a separate plain-JVM Gradle project, **`tools/checker-test/`**. It compiles only the Android-free source files (Kana, Songs, KanjiDict, JaText, Vocabulary, StrokeData, WritingChecker, Verses, BibleBooks, BibleText, LineGrouper, InkEraser, DocText, BackupArchive) and their tests, straight from `app/src`:

  ```bash
  ./gradlew -p tools/checker-test test --console=plain --no-daemon
  # results: tools/checker-test/build/test-results/test/*.xml   (48 tests)
  ```

  It adds `org.json:json` because `BackupArchive` uses `org.json`, which is built into Android. `BibleTest` reads the real asset through the `bible.asset` system property. Other tests load `strokes.dat` and `kanji.dat` through `TestAssets` (system property `assets.dir`). When you add a pure source file or test, add it to the `include(...)` lists in `tools/checker-test/build.gradle.kts`.

## Recognition models (ML Kit)

| Use | Library | Model |
|---|---|---|
| Handwriting practice and grading (Write, Builder, Quiz, Verses) | `com.google.mlkit:digital-ink-recognition:18.1.0` | Digital Ink language tag **`ja`**, downloaded on first launch (~20 MB) via `RemoteModelManager` (`ink/HandwritingRecognizer.kt`) |
| Notes → "Convert to text" (English option) | same | **`en-US`**, downloaded the first time it's used |
| Reading text in imported PDF pages and pictures | `com.google.android.gms:play-services-mlkit-text-recognition-japanese:16.0.2` | Japanese + Latin text recognition through Google Play services. The manifest's `com.google.mlkit.vision.DEPENDENCIES = ocr_japanese` downloads it at install (`ink/PageTextReader.kt`) |

`kotlinx-coroutines-play-services` provides `Task.await()`.

Grading isn't only recognizer top-N matching. `ink/WritingChecker.kt` also checks the stroke count, order and direction, plus a whole-path shape deviation against the stroke templates in `data/StrokeData.kt`, with Relaxed/Standard/Strict thresholds. `WritingCheckerTest` calibrates it against KanjiVG: simulated natural handwriting of every kana and all 2,230 kanji must pass Standard, while reversed, reordered and wrong-shape strokes must fail. Strokes shorter than 26% of the character (dots, ticks) skip the shape check. Kana with common alternate stroke counts (き, さ, そ, り, ふ…) accept both, and look-alikes written alone (カ/力, ヘ/へ, ロ/口, ー/一, small/large kana) are accepted.

## Assets and data files

| File | What | How it was made |
|---|---|---|
| `app/src/main/assets/strokes.dat` | Stroke-order polylines for hiragana, katakana, ー, 々, every kanji in kanji.dat and any other kanji in `Verses.kt`/`Songs.kt` (rerun after adding a song) (2,411 characters, ~380 KB gzipped TSV, coordinates 0–1000) | `tools/gen/gen_strokes.py <kanjivg-checkout> <kanji-data/kanji.json> app/src/main/assets/strokes.dat` (bezier sampling + RDP simplification) |
| `app/src/main/assets/kanji.dat` | 2,230 kanji: JLPT level, grade, strokes, meanings, on/kun readings, up to a few example words | `tools/gen/gen_kanji.py <kanji-data/kanji.json> <jmdict-eng-common.json> app/src/main/assets/kanji.dat` |
| `app/src/main/assets/bible.dat` | Whole Bible, Japanese 口語訳 (1955, public domain) + KJV: 31,104 verses as **gzipped TSV** (~2.9 MB) | `tools/gen/gen_bible.py <bbl-checkout> app/src/main/assets/bible.dat` |
| `app/src/main/java/com/nihongopen/data/Verses.kt` | 34 built-in themed verses (generated Kotlin) | `tools/gen/gen_verses.py <bbl-checkout> <out.kt>` |
| `data/Vocabulary.kt` | 120 vocabulary words (hand-written), plus each song's key words | |
| `data/Songs.kt` | Songs (hand-written). Each section becomes a `Verse` with `customId = "song:<song>:<section>"`, so the verse tools, key-word edits (`VerseLibrary.withKeyEdits`) and progress work on it. To add a song, add a `Song` to `Songs.all`; `SongsTest` checks every phrase has stroke data and each kana reading matches its line | |

- Sources: KanjiVG (github.com/KanjiVG/kanjivg, CC BY-SA 3.0); davidluzgouveia/kanji-data `kanji.json` (only its KANJIDIC fields and JLPT levels are used, not the WaniKani fields); jmdict-simplified `jmdict-eng-common` (CC BY-SA 4.0); nehemiaharchives/bbl (`jc` and `kjv` texts under `resources/bbltexts`).
- About 19 kanji (分, 的, 無…) have only a pre-2010 JLPT level in kanji-data; `gen_kanji.py` maps it to N5–N1 (old 4→N5, 3→N4, 2→N3, 1→N1).
- Example words: JMdict common words of up to 4 characters, written in kanji + hiragana only, whose kanji are all at the same or an easier level. About 200 harder kanji have none.
- **Gotcha: the assets are named `.dat` on purpose.** AGP decompresses `*.gz` assets during packaging, so a `.gz` would ship uncompressed and the gzip loaders would fail.

## Where the user's data lives (and what Backup covers)

- `SharedPreferences` **`progress`**: streak, Leitner flashcard boxes, practiced letters, verse completion, strictness.
- `SharedPreferences` **`verse_library`**: custom themes, saved passages, key-word edits (JSON).
- `files/notes/<id>.json` holds notes, with strokes normalized to page width. `files/notes/img/*.jpg` holds imported page images.
- Home › **Backup & restore** packs all of the above into one .zip (`data/BackupArchive.kt`, format v1) and restores it, replacing the current data.

## Layout

`ink/` holds the S Pen surface (`InkView`: pressure, palm rejection, side-button and precise erasers, ruled scrolling pages), the recognizers, and the eraser and line-grouping geometry. `data/` holds models, storage, Bible, importer and backup. `ui/` holds the Compose screens. `speech/` holds Japanese TTS.
