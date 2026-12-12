package com.nihongopen.ui

import android.widget.Toast
import androidx.activity.compose.rememberLauncherForActivityResult
import androidx.activity.result.contract.ActivityResultContracts
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.outlined.Backup
import androidx.compose.material.icons.outlined.Restore
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.Card
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.Icon
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableLongStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.platform.LocalContext
import androidx.compose.ui.unit.dp
import com.nihongopen.data.Backup
import com.nihongopen.data.BackupArchive
import kotlinx.coroutines.launch
import java.text.DateFormat
import java.util.Date

/** Home-screen card: back up everything to one file, or restore from one. */
@Composable
fun BackupCard() {
    val context = LocalContext.current
    val scope = rememberCoroutineScope()
    val backup = remember { Backup(context.applicationContext) }
    var busy by remember { mutableStateOf(false) }
    var last by remember { mutableLongStateOf(backup.lastBackup) }
    var pending by remember { mutableStateOf<BackupArchive.Contents?>(null) }
    var error by remember { mutableStateOf<String?>(null) }
    val fmt = remember { DateFormat.getDateTimeInstance(DateFormat.MEDIUM, DateFormat.SHORT) }

    val create = rememberLauncherForActivityResult(ActivityResultContracts.CreateDocument("application/zip")) { uri ->
        uri ?: return@rememberLauncherForActivityResult
        busy = true
        scope.launch {
            try {
                val info = backup.backup(uri)
                last = backup.lastBackup
                Toast.makeText(context, "Backed up ${info.notes} note${if (info.notes == 1) "" else "s"} and your progress", Toast.LENGTH_LONG).show()
            } catch (e: Exception) {
                error = "Backup failed: ${e.message ?: e.javaClass.simpleName}"
            } finally { busy = false }
        }
    }
    val open = rememberLauncherForActivityResult(ActivityResultContracts.OpenDocument()) { uri ->
        uri ?: return@rememberLauncherForActivityResult
        busy = true
        scope.launch {
            try { pending = backup.read(uri) }
            catch (e: BackupArchive.InvalidBackup) { error = e.message }
            catch (e: Exception) { error = "Couldn't read the backup: ${e.message ?: e.javaClass.simpleName}" }
            finally { busy = false }
        }
    }

    Card {
        Column(Modifier.padding(20.dp).fillMaxWidth(), verticalArrangement = Arrangement.spacedBy(8.dp)) {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Icon(Icons.Outlined.Backup, null)
                Spacer(Modifier.width(8.dp))
                Text("Backup & restore", style = MaterialTheme.typography.titleMedium)
            }
            Text(
                "Saves your notes (handwriting, text, imported pages), verse library, themes, key words, streak and " +
                    "flashcard progress into one file. Save it to Google Drive so it's safe even if the app is uninstalled — " +
                    "restore it on a new install (e.g. after switching to the Google Play version).",
                style = MaterialTheme.typography.bodyMedium,
            )
            Text(
                if (last > 0) "Last backup: ${fmt.format(Date(last))}" else "No backup made yet",
                style = MaterialTheme.typography.labelMedium, color = MaterialTheme.colorScheme.onSurfaceVariant,
            )
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp), verticalAlignment = Alignment.CenterVertically) {
                Button(onClick = { create.launch(backup.suggestedName()) }, enabled = !busy) {
                    Icon(Icons.Outlined.Backup, null, Modifier.size(18.dp)); Spacer(Modifier.width(6.dp)); Text("Back up now")
                }
                OutlinedButton(onClick = { open.launch(arrayOf("application/zip", "application/x-zip-compressed", "application/octet-stream")) }, enabled = !busy) {
                    Icon(Icons.Outlined.Restore, null, Modifier.size(18.dp)); Spacer(Modifier.width(6.dp)); Text("Restore…")
                }
                if (busy) CircularProgressIndicator(Modifier.size(22.dp), strokeWidth = 2.dp)
            }
        }
    }

    pending?.let { c ->
        AlertDialog(
            onDismissRequest = { pending = null },
            title = { Text("Restore this backup?") },
            text = {
                Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    Text("Made ${fmt.format(Date(c.info.created))}")
                    Text("${c.info.notes} note${if (c.info.notes == 1) "" else "s"}, ${c.info.images} imported page image${if (c.info.images == 1) "" else "s"}, progress and verse library.")
                    Text(
                        "This REPLACES everything currently in the app. Back up first if you want to keep it. The app will restart.",
                        color = MaterialTheme.colorScheme.error,
                    )
                }
            },
            confirmButton = {
                TextButton(onClick = {
                    pending = null; busy = true
                    scope.launch {
                        try {
                            backup.restore(c)
                            Toast.makeText(context, "Restored — restarting…", Toast.LENGTH_SHORT).show()
                            kotlinx.coroutines.delay(600)
                            backup.restartApp()
                        } catch (e: Exception) {
                            busy = false
                            error = "Restore failed: ${e.message ?: e.javaClass.simpleName}"
                        }
                    }
                }) { Text("Replace & restore") }
            },
            dismissButton = { TextButton(onClick = { pending = null }) { Text("Cancel") } },
        )
    }
    error?.let { msg ->
        AlertDialog(
            onDismissRequest = { error = null },
            title = { Text("Backup") },
            text = { Text(msg) },
            confirmButton = { TextButton(onClick = { error = null }) { Text("OK") } },
        )
    }
}
