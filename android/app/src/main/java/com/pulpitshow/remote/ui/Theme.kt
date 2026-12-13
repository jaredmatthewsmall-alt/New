package com.pulpitshow.remote.ui

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

// The same colours as the PulpitShow control window
val Bg = Color(0xFF1F2125)
val Panel = Color(0xFF2A2D32)
val Panel2 = Color(0xFF363A40)
val Line = Color(0xFF44494F)
val Muted = Color(0xFFB4B9C1)
val Accent = Color(0xFFF5C518)
val Blue = Color(0xFF12305A)
val Blue2 = Color(0xFF1C4580)
val Blue3 = Color(0xFF2A5BA3)
val Danger = Color(0xFFC0392B)
val Warn = Color(0xFFE67E22)

private val scheme = darkColorScheme(
    primary = Accent,
    onPrimary = Color(0xFF111111),
    primaryContainer = Blue2,
    onPrimaryContainer = Color.White,
    secondary = Blue3,
    onSecondary = Color.White,
    secondaryContainer = Blue2,
    onSecondaryContainer = Color.White,
    background = Bg,
    onBackground = Color.White,
    surface = Bg,
    onSurface = Color.White,
    surfaceVariant = Panel,
    onSurfaceVariant = Muted,
    surfaceContainer = Panel,
    surfaceContainerLow = Panel,
    surfaceContainerHigh = Panel2,
    surfaceContainerHighest = Panel2,
    outline = Line,
    outlineVariant = Line,
    error = Color(0xFFFF6B5E)
)

@Composable
fun PulpitTheme(content: @Composable () -> Unit) = MaterialTheme(colorScheme = scheme, content = content)
