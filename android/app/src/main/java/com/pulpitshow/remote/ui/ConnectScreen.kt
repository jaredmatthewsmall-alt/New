package com.pulpitshow.remote.ui

import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.imePadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.text.KeyboardActions
import androidx.compose.foundation.text.KeyboardOptions
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.CircularProgressIndicator
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.saveable.rememberSaveable
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.focus.FocusRequester
import androidx.compose.ui.focus.focusRequester
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.text.input.ImeAction
import androidx.compose.ui.text.input.KeyboardType
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import androidx.compose.ui.res.painterResource
import com.pulpitshow.remote.R
import com.pulpitshow.remote.Conn
import com.pulpitshow.remote.RemoteViewModel
import com.pulpitshow.remote.Server

@Composable
fun ConnectScreen(vm: RemoteViewModel) {
    val saved = remember { vm.savedServer }
    var host by rememberSaveable { mutableStateOf(saved?.host.orEmpty()) }
    var port by rememberSaveable { mutableStateOf((saved?.port ?: 1789).toString()) }
    var pin by rememberSaveable { mutableStateOf(saved?.pin.orEmpty()) }
    var name by rememberSaveable { mutableStateOf<String?>(null) }
    val conn by vm.conn.collectAsState()
    val found by vm.found.collectAsState()
    val finding by vm.finding.collectAsState()
    val pinFocus = remember { FocusRequester() }

    val canConnect = host.isNotBlank() && pin.isNotBlank() && port.toIntOrNull() != null
    fun go() { if (canConnect) vm.connect(Server(host.trim(), port.toInt(), pin.trim()), name) }

    Column(
        Modifier.fillMaxSize().statusBarsPadding().imePadding().verticalScroll(rememberScrollState()).padding(20.dp),
        verticalArrangement = Arrangement.spacedBy(14.dp)
    ) {
        // Logo: the pillar mark, PILLAR, and a yellow rule, as in the Pillar logo
        Column(Modifier.fillMaxWidth().padding(top = 8.dp, bottom = 4.dp), horizontalAlignment = Alignment.CenterHorizontally) {
            Image(painterResource(R.drawable.pillar_mark), contentDescription = null, modifier = Modifier.size(width = 78.dp, height = 76.dp))
            Spacer(Modifier.height(14.dp))
            Text("PILLAR", fontSize = 34.sp, fontWeight = FontWeight.ExtraBold, letterSpacing = 3.sp)
            Spacer(Modifier.height(6.dp))
            Box(Modifier.width(96.dp).height(4.dp).background(Accent))
            Spacer(Modifier.height(10.dp))
            Text("Remote", color = Muted, fontSize = 15.sp, letterSpacing = 2.sp)
        }

        InfoCard {
            Text("1. On the computer", fontWeight = FontWeight.SemiBold)
            Text("In Pillar, click 📱 Remote in the toolbar and turn on “Allow phones to control Pillar”. Keep this phone on the same Wi-Fi network as the computer.", color = Muted, fontSize = 14.sp)
        }

        InfoCard {
            Row(verticalAlignment = Alignment.CenterVertically) {
                Text("2. Find the computer", fontWeight = FontWeight.SemiBold, modifier = Modifier.weight(1f))
                OutlinedButton(onClick = { vm.find() }, enabled = !finding) {
                    if (finding) { CircularProgressIndicator(Modifier.size(16.dp), strokeWidth = 2.dp); Spacer(Modifier.width(8.dp)) }
                    Text(if (finding) "Searching…" else "Find")
                }
            }
            if (found.isEmpty() && !finding) Text("Tap Find, or type the address shown in Pillar's Remote window below.", color = Muted, fontSize = 14.sp)
            for (f in found) {
                Row(
                    Modifier.fillMaxWidth().clip(RoundedCornerShape(8.dp))
                        .background(if (f.host == host && f.port.toString() == port) Blue2 else Panel2)
                        .clickable { host = f.host; port = f.port.toString(); name = f.name; pinFocus.requestFocus() }
                        .padding(12.dp),
                    verticalAlignment = Alignment.CenterVertically
                ) {
                    Text("🖥", fontSize = 22.sp)
                    Spacer(Modifier.width(12.dp))
                    Column(Modifier.weight(1f)) {
                        Text(f.name, fontWeight = FontWeight.SemiBold)
                        Text("${f.host}:${f.port}", color = Muted, fontSize = 13.sp)
                    }
                }
            }
        }

        InfoCard {
            Text("3. Connect", fontWeight = FontWeight.SemiBold)
            Row(horizontalArrangement = Arrangement.spacedBy(10.dp)) {
                OutlinedTextField(
                    value = host, onValueChange = { host = it.trim(); name = null }, label = { Text("Computer address") },
                    placeholder = { Text("192.168.1.20") }, singleLine = true, modifier = Modifier.weight(1f),
                    keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Uri, imeAction = ImeAction.Next)
                )
                OutlinedTextField(
                    value = port, onValueChange = { v -> port = v.filter { it.isDigit() }.take(5) }, label = { Text("Port") },
                    singleLine = true, modifier = Modifier.width(96.dp),
                    keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.Number, imeAction = ImeAction.Next)
                )
            }
            OutlinedTextField(
                value = pin, onValueChange = { v -> pin = v.filter { it.isDigit() }.take(12) }, label = { Text("PIN") },
                singleLine = true, modifier = Modifier.fillMaxWidth().focusRequester(pinFocus),
                keyboardOptions = KeyboardOptions(keyboardType = KeyboardType.NumberPassword, imeAction = ImeAction.Go),
                keyboardActions = KeyboardActions(onGo = { go() })
            )
            when (val c = conn) {
                is Conn.Failed -> Text(c.reason, color = MaterialTheme.colorScheme.error, fontSize = 14.sp)
                is Conn.Reconnecting -> Text(c.reason, color = MaterialTheme.colorScheme.error, fontSize = 14.sp)
                else -> {}
            }
            Button(onClick = { go() }, enabled = canConnect && conn != Conn.Connecting, modifier = Modifier.fillMaxWidth().height(50.dp)) {
                if (conn == Conn.Connecting) { CircularProgressIndicator(Modifier.size(18.dp), strokeWidth = 2.dp, color = Color(0xFF111111)); Spacer(Modifier.width(10.dp)) }
                Text(if (conn == Conn.Connecting) "Connecting…" else "Connect", fontSize = 16.sp, fontWeight = FontWeight.SemiBold)
            }
        }
        Text(
            "Can't connect? Check that Remote is on in Pillar, that both devices use the same Wi-Fi network, and that Windows Firewall allows Pillar on private networks.",
            color = Muted, fontSize = 13.sp
        )
    }
}

@Composable
fun InfoCard(content: @Composable () -> Unit) {
    Column(
        Modifier.fillMaxWidth().clip(RoundedCornerShape(12.dp)).background(Panel).padding(16.dp),
        verticalArrangement = Arrangement.spacedBy(10.dp)
    ) { content() }
}
