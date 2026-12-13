package com.pulpitshow.remote.ui

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.heightIn
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.layout.widthIn
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material.icons.Icons
import androidx.compose.material.icons.filled.MoreVert
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.Checkbox
import androidx.compose.material3.DropdownMenu
import androidx.compose.material3.DropdownMenuItem
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Icon
import androidx.compose.material3.IconButton
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.PrimaryScrollableTabRow
import androidx.compose.material3.Scaffold
import androidx.compose.material3.SnackbarHost
import androidx.compose.material3.SnackbarHostState
import androidx.compose.material3.Tab
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.asImageBitmap
import androidx.compose.ui.hapticfeedback.HapticFeedbackType
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.platform.LocalHapticFeedback
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.style.TextAlign
import androidx.compose.ui.text.style.TextOverflow
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.res.painterResource
import com.pulpitshow.remote.R
import com.pulpitshow.remote.Conn
import com.pulpitshow.remote.RemoteState
import com.pulpitshow.remote.RemoteViewModel
import com.pulpitshow.remote.Tab as RTab

@Composable
fun PillarRemoteApp(vm: RemoteViewModel) {
    val conn by vm.conn.collectAsState()
    val state by vm.state.collectAsState()
    val snack = remember { SnackbarHostState() }
    LaunchedEffect(Unit) { vm.messages.collect { snack.currentSnackbarData?.dismiss(); snack.showSnackbar(it) } }

    Scaffold(snackbarHost = { SnackbarHost(snack) }, containerColor = Bg) { pad ->
        Box(Modifier.padding(pad)) {
            val s = state
            if (s == null || conn == Conn.Idle || conn is Conn.Failed) ConnectScreen(vm)
            else ControlScreen(vm, s, conn)
        }
    }
}

@Composable
fun ControlScreen(vm: RemoteViewModel, s: RemoteState, conn: Conn) {
    BoxWithConstraints(Modifier.fillMaxSize().statusBarsPadding().navigationBarsPadding()) {
        val w = maxWidth
        val h = maxHeight
        val wide = w > 700.dp && w > h
        if (wide) {
            Row(Modifier.fillMaxSize()) {
                Column(Modifier.width(w * 0.42f).fillMaxHeight().padding(10.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    TopBar(vm, conn)
                    LivePanel(vm, s, Modifier.weight(1f, fill = false))
                    NavButtons(vm, s)
                    QuickButtons(vm, s)
                }
                Column(Modifier.weight(1f).fillMaxHeight()) { TabsArea(vm, s) }
            }
        } else {
            Column(Modifier.fillMaxSize()) {
                Column(Modifier.padding(horizontal = 10.dp, vertical = 6.dp), verticalArrangement = Arrangement.spacedBy(8.dp)) {
                    TopBar(vm, conn)
                    LivePanel(vm, s, Modifier.heightIn(max = h * 0.19f))
                    NavButtons(vm, s)
                    QuickButtons(vm, s)
                }
                TabsArea(vm, s)
            }
        }
    }
}

@Composable
private fun TopBar(vm: RemoteViewModel, conn: Conn) {
    var menu by remember { mutableStateOf(false) }
    val volumeKeys by vm.volumeKeys.collectAsState()
    val keepOn by vm.keepScreenOn.collectAsState()
    val showPreview by vm.showPreview.collectAsState()
    Column {
        Row(verticalAlignment = Alignment.CenterVertically) {
            Image(painterResource(R.drawable.pillar_mark), contentDescription = null, modifier = Modifier.size(width = 24.dp, height = 23.dp))
            Spacer(Modifier.width(10.dp))
            Column(Modifier.weight(1f)) {
                Text("PILLAR", fontWeight = FontWeight.ExtraBold, fontSize = 16.sp, letterSpacing = 2.sp)
                Row(verticalAlignment = Alignment.CenterVertically) {
                    Box(Modifier.size(8.dp).clip(CircleShape).background(if (conn == Conn.Connected) Color(0xFF2ECC71) else Warn))
                    Spacer(Modifier.width(6.dp))
                    Text(vm.serverName, color = Muted, fontSize = 12.sp, maxLines = 1, overflow = TextOverflow.Ellipsis)
                }
            }
            Box {
                IconButton(onClick = { menu = true }) { Icon(Icons.Default.MoreVert, contentDescription = "Menu") }
                DropdownMenu(expanded = menu, onDismissRequest = { menu = false }) {
                    CheckItem("Volume buttons change slides", volumeKeys) { vm.setVolumeKeys(!volumeKeys) }
                    CheckItem("Keep the screen on", keepOn) { vm.setKeepScreenOn(!keepOn) }
                    CheckItem("Show the live picture", showPreview) { vm.setShowPreview(!showPreview) }
                    HorizontalDivider()
                    DropdownMenuItem(text = { Text("Disconnect") }, onClick = { menu = false; vm.disconnect() })
                }
            }
        }
        if (conn is Conn.Reconnecting) {
            Row(
                Modifier.fillMaxWidth().padding(top = 4.dp).clip(RoundedCornerShape(8.dp)).background(Color(0xFF5A3A12)).padding(horizontal = 10.dp, vertical = 6.dp),
                verticalAlignment = Alignment.CenterVertically
            ) {
                Text("Reconnecting… ${conn.reason}", fontSize = 13.sp, modifier = Modifier.weight(1f), maxLines = 2, overflow = TextOverflow.Ellipsis)
                TextButton(onClick = { vm.reconnectNow() }) { Text("Retry") }
            }
        }
    }
}

@Composable
private fun CheckItem(label: String, checked: Boolean, onClick: () -> Unit) {
    DropdownMenuItem(
        text = { Text(label) },
        leadingIcon = { Checkbox(checked = checked, onCheckedChange = null) },
        onClick = onClick
    )
}

@Composable
private fun LivePanel(vm: RemoteViewModel, s: RemoteState, modifier: Modifier) {
    val bmp by vm.preview.collectAsState()
    val showPreview by vm.showPreview.collectAsState()
    Column(verticalArrangement = Arrangement.spacedBy(4.dp)) {
        if (showPreview) {
            Box(
                modifier.aspectRatio(16f / 9f, matchHeightConstraintsFirst = true).align(Alignment.CenterHorizontally)
                    .clip(RoundedCornerShape(8.dp)).background(Color.Black).border(2.dp, Accent, RoundedCornerShape(8.dp)),
                contentAlignment = Alignment.Center
            ) {
                val b = bmp
                if (b != null) Image(b.asImageBitmap(), contentDescription = "Live output", contentScale = ContentScale.Fit, modifier = Modifier.fillMaxSize())
                else Text("Live picture", color = Muted, fontSize = 12.sp)
            }
        }
        Row(verticalAlignment = Alignment.CenterVertically, horizontalArrangement = Arrangement.spacedBy(6.dp)) {
            Text("LIVE", color = Color(0xFF111111), fontSize = 10.sp, fontWeight = FontWeight.Bold,
                modifier = Modifier.clip(RoundedCornerShape(3.dp)).background(Accent).padding(horizontal = 5.dp, vertical = 1.dp))
            Text(s.live.label.ifBlank { "Nothing live" }, fontSize = 14.sp, fontWeight = FontWeight.SemiBold, maxLines = 1, overflow = TextOverflow.Ellipsis, modifier = Modifier.weight(1f))
            if (!s.audienceOn) Badge("Output off", Danger)
            if (s.live.black) Badge("Black", Danger)
            if (s.live.hidden) Badge("Text hidden", Warn)
        }
    }
}

@Composable
fun Badge(text: String, color: Color) {
    Text(text, fontSize = 11.sp, fontWeight = FontWeight.SemiBold, color = Color.White,
        modifier = Modifier.clip(RoundedCornerShape(4.dp)).background(color).padding(horizontal = 6.dp, vertical = 2.dp))
}

@Composable
private fun NavButtons(vm: RemoteViewModel, s: RemoteState) {
    val haptic = LocalHapticFeedback.current
    Row(horizontalArrangement = Arrangement.spacedBy(8.dp)) {
        OutlinedButton(
            onClick = { haptic.performHapticFeedback(HapticFeedbackType.LongPress); vm.prev() },
            modifier = Modifier.weight(1f).height(68.dp), shape = RoundedCornerShape(10.dp),
            border = BorderStroke(1.dp, Line)
        ) { Text("◀  Prev", fontSize = 18.sp, fontWeight = FontWeight.SemiBold, color = Color.White) }
        Button(
            onClick = { haptic.performHapticFeedback(HapticFeedbackType.LongPress); vm.next() },
            modifier = Modifier.weight(1.6f).height(68.dp), shape = RoundedCornerShape(10.dp)
        ) { Text("Next  ▶", fontSize = 20.sp, fontWeight = FontWeight.Bold) }
    }
}

@Composable
private fun QuickButtons(vm: RemoteViewModel, s: RemoteState) {
    Row(horizontalArrangement = Arrangement.spacedBy(6.dp)) {
        Quick("Black", s.live.black, Modifier.weight(1f)) { vm.send("black") }
        Quick("Hide text", s.live.hidden, Modifier.weight(1f)) { vm.send("hide") }
        Quick("Clear media", s.live.mediaName != null && !s.live.mediaIsLogo, Modifier.weight(1f)) { vm.send("clearMedia") }
        Quick("Logo", s.live.mediaIsLogo, Modifier.weight(1f)) { vm.send("logo") }
        Quick("Clear all", false, Modifier.weight(1f), danger = true) { vm.send("clearAll") }
    }
}

@Composable
private fun Quick(label: String, on: Boolean, modifier: Modifier, danger: Boolean = false, onClick: () -> Unit) {
    val haptic = LocalHapticFeedback.current
    Button(
        onClick = { haptic.performHapticFeedback(HapticFeedbackType.TextHandleMove); onClick() },
        modifier = modifier.height(48.dp).widthIn(min = 10.dp),
        shape = RoundedCornerShape(8.dp),
        contentPadding = androidx.compose.foundation.layout.PaddingValues(horizontal = 2.dp),
        colors = ButtonDefaults.buttonColors(
            containerColor = when { on -> Accent; danger -> Color(0xFF4A1F2E); else -> Panel2 },
            contentColor = if (on) Color(0xFF111111) else Color.White
        )
    ) { Text(label, fontSize = 12.sp, textAlign = TextAlign.Center, lineHeight = 13.sp, maxLines = 2) }
}

@OptIn(androidx.compose.material3.ExperimentalMaterial3Api::class)
@Composable
private fun TabsArea(vm: RemoteViewModel, s: RemoteState) {
    val tab by vm.tab.collectAsState()
    Column(Modifier.fillMaxSize()) {
        PrimaryScrollableTabRow(selectedTabIndex = tab.ordinal, edgePadding = 8.dp, containerColor = Bg) {
            RTab.entries.forEach { t ->
                Tab(selected = t == tab, onClick = { vm.tab.value = t }, text = { Text(t.label, fontSize = 14.sp) })
            }
        }
        Box(Modifier.fillMaxSize()) {
            when (tab) {
                RTab.Slides -> SlidesTab(vm, s)
                RTab.Playlist -> PlaylistTab(vm, s)
                RTab.Bible -> BibleTab(vm, s)
                RTab.Songs -> SongsTab(vm, s)
                RTab.Media -> MediaTab(vm, s)
                RTab.Stage -> StageTab(vm, s)
                RTab.Macros -> MacrosTab(vm, s)
            }
        }
    }
}
