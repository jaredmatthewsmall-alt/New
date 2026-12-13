package com.pulpitshow.remote

import android.os.Bundle
import android.view.KeyEvent
import android.view.WindowManager
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.viewModels
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import com.pulpitshow.remote.ui.PulpitRemoteApp
import com.pulpitshow.remote.ui.PulpitTheme

class MainActivity : ComponentActivity() {
    private val vm: RemoteViewModel by viewModels()

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        setContent {
            val keepOn by vm.keepScreenOn.collectAsState()
            val conn by vm.conn.collectAsState()
            LaunchedEffect(keepOn, conn) {
                if (keepOn && conn != Conn.Idle) window.addFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
                else window.clearFlags(WindowManager.LayoutParams.FLAG_KEEP_SCREEN_ON)
            }
            PulpitTheme { PulpitRemoteApp(vm) }
        }
    }

    override fun onStart() { super.onStart(); vm.setVisible(true) }
    override fun onStop() { vm.setVisible(false); super.onStop() }

    // Volume up = next slide, volume down = previous (like a clicker). Can be turned off in the menu.
    private fun volumeNav(): Boolean = vm.volumeKeys.value && vm.conn.value == Conn.Connected

    override fun onKeyDown(keyCode: Int, event: KeyEvent): Boolean {
        when (keyCode) {
            KeyEvent.KEYCODE_VOLUME_UP -> if (volumeNav()) { if (event.repeatCount == 0) vm.next(); return true }
            KeyEvent.KEYCODE_VOLUME_DOWN -> if (volumeNav()) { if (event.repeatCount == 0) vm.prev(); return true }
            // Bluetooth presentation clickers and keyboards
            KeyEvent.KEYCODE_PAGE_DOWN, KeyEvent.KEYCODE_MEDIA_NEXT -> if (vm.conn.value == Conn.Connected) { vm.next(); return true }
            KeyEvent.KEYCODE_PAGE_UP, KeyEvent.KEYCODE_MEDIA_PREVIOUS -> if (vm.conn.value == Conn.Connected) { vm.prev(); return true }
        }
        return super.onKeyDown(keyCode, event)
    }

    override fun onKeyUp(keyCode: Int, event: KeyEvent): Boolean {
        if ((keyCode == KeyEvent.KEYCODE_VOLUME_UP || keyCode == KeyEvent.KEYCODE_VOLUME_DOWN) && volumeNav()) return true
        return super.onKeyUp(keyCode, event)
    }
}
