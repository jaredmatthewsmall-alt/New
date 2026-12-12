package com.nihongopen.data

import android.content.Context
import android.content.Intent
import android.net.Uri
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.withContext
import java.io.File
import java.time.LocalDate

/** Backs up / restores all of the app's data to a single .zip the user keeps (e.g. on Google Drive). */
class Backup(private val context: Context) {
    private val notesDir get() = File(context.filesDir, "notes")
    private val meta = context.getSharedPreferences("backup_meta", Context.MODE_PRIVATE)

    val lastBackup: Long get() = meta.getLong("last", 0L)

    fun suggestedName(): String = "NihongoPen-backup-${LocalDate.now()}.zip"

    suspend fun backup(uri: Uri): BackupArchive.Info = withContext(Dispatchers.IO) {
        val prefs = PREFS.associateWith { context.getSharedPreferences(it, Context.MODE_PRIVATE).all.toMap() }
        val out = context.contentResolver.openOutputStream(uri, "wt") ?: error("Couldn't open the file for writing")
        out.use { BackupArchive.write(it, prefs, notesDir) }
            .also { meta.edit().putLong("last", System.currentTimeMillis()).apply() }
    }

    suspend fun read(uri: Uri): BackupArchive.Contents = withContext(Dispatchers.IO) {
        val input = context.contentResolver.openInputStream(uri) ?: throw BackupArchive.InvalidBackup("Couldn't open that file.")
        input.use { BackupArchive.read(it) }
    }

    /** Replace all app data with the backup. The app must restart afterwards ([restartApp]). */
    suspend fun restore(c: BackupArchive.Contents) = withContext(Dispatchers.IO) {
        for (name in PREFS) {
            val values = c.prefs[name] ?: continue
            val ed = context.getSharedPreferences(name, Context.MODE_PRIVATE).edit().clear()
            for ((k, v) in values) {
                when (v) {
                    is Boolean -> ed.putBoolean(k, v)
                    is Int -> ed.putInt(k, v)
                    is Long -> ed.putLong(k, v)
                    is Float -> ed.putFloat(k, v)
                    is String -> ed.putString(k, v)
                    is Set<*> -> ed.putStringSet(k, v.map { it.toString() }.toSet())
                }
            }
            ed.commit()
        }
        BackupArchive.restoreNotes(c, notesDir)
    }

    /** Relaunch so every screen reloads the restored data. */
    fun restartApp() {
        val launch = context.packageManager.getLaunchIntentForPackage(context.packageName) ?: return
        context.startActivity(Intent.makeRestartActivityTask(launch.component))
        Runtime.getRuntime().exit(0)
    }

    companion object {
        /** Settings files that hold user data (learning progress, verse library). */
        val PREFS = listOf("progress", "verse_library")
    }
}
