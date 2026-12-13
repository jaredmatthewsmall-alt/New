package com.pulpitshow.remote.ui

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.darkColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

// Pillar colours: navy, white and yellow from the logo (same as the desktop app)
val Bg = Color(0xFF0A1530)
val Panel = Color(0xFF111F40)
val Panel2 = Color(0xFF1A2B52)
val Line = Color(0xFF2B3D68)
val Muted = Color(0xFFAAB5CC)
val Accent = Color(0xFFFDC906)
val Blue = Color(0xFF011F53)
val Blue2 = Color(0xFF1C4290)
val Blue3 = Color(0xFF2A5BC2)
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
fun PillarTheme(content: @Composable () -> Unit) = MaterialTheme(colorScheme = scheme, content = content)
