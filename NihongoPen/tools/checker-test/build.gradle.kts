plugins { kotlin("jvm") version "2.0.21" }
repositories { mavenCentral() }
val app = rootDir.resolve("../../app/src").canonicalPath
sourceSets {
    main { kotlin.srcDirs(emptyList<String>()); kotlin.setSrcDirs(listOf<String>()) }
}
kotlin.sourceSets["main"].kotlin.srcDir(files()) 
dependencies {
    implementation("org.json:json:20240303"); testImplementation("junit:junit:4.13.2") }
kotlin.sourceSets["main"].kotlin.setSrcDirs(listOf("$app/main/java/com/nihongopen/data/Kana.kt", "$app/main/java/com/nihongopen/data/StrokeData.kt", "$app/main/java/com/nihongopen/ink/WritingChecker.kt").map { file(it).parentFile }.distinct())
kotlin.sourceSets["main"].kotlin.include("**/Kana.kt", "**/Songs.kt", "**/KanjiDict.kt", "**/JaText.kt", "**/Vocabulary.kt", "**/StrokeData.kt", "**/WritingChecker.kt", "**/Verses.kt", "**/BibleBooks.kt", "**/BibleText.kt", "**/LineGrouper.kt", "**/InkEraser.kt", "**/DocText.kt", "**/BackupArchive.kt")
kotlin.sourceSets["test"].kotlin.setSrcDirs(listOf("$app/test/java"))
kotlin.sourceSets["test"].kotlin.include("**/TestAssets.kt", "**/SongsTest.kt", "**/KanaTest.kt", "**/WritingCheckerTest.kt", "**/VersesTest.kt", "**/BibleTest.kt", "**/LineGrouperTest.kt", "**/InkEraserTest.kt", "**/DocTextTest.kt", "**/BackupArchiveTest.kt")
kotlin { jvmToolchain(21) }
tasks.test { systemProperty("bible.asset", "$app/main/assets/bible.dat"); systemProperty("assets.dir", "$app/main/assets"); maxHeapSize = "2g";  testLogging { showStandardStreams = true; events("passed", "failed"); exceptionFormat = org.gradle.api.tasks.testing.logging.TestExceptionFormat.FULL } }
