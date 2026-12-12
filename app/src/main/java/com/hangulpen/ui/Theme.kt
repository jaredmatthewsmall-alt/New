package com.hangulpen.ui

import androidx.compose.foundation.isSystemInDarkTheme
import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Typography
import androidx.compose.material3.darkColorScheme
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color

// Palette inspired by dancheong (traditional Korean decorative painting)
val Red = Color(0xFFC0392B)
val Blue = Color(0xFF1F4E79)
val Jade = Color(0xFF2E7D5B)
val Ink = Color(0xFF1F2A44)
val Paper = Color(0xFFF7F2EA)
val Good = Color(0xFF2E9E5B)
val Bad = Color(0xFFD64545)

private val Light = lightColorScheme(
    primary = Red,
    onPrimary = Color.White,
    primaryContainer = Color(0xFFFADAD5),
    onPrimaryContainer = Color(0xFF5C1A12),
    secondary = Blue,
    onSecondary = Color.White,
    secondaryContainer = Color(0xFFD5E3F3),
    onSecondaryContainer = Color(0xFF0E2840),
    tertiary = Jade,
    tertiaryContainer = Color(0xFFCDEBDA),
    onTertiaryContainer = Color(0xFF0B3523),
    background = Paper,
    onBackground = Ink,
    surface = Color(0xFFFFFCF7),
    onSurface = Ink,
    surfaceVariant = Color(0xFFEDE6DA),
    surfaceContainer = Color(0xFFF2ECE2),
    surfaceContainerHigh = Color(0xFFECE5D9),
)

private val Dark = darkColorScheme(
    primary = Color(0xFFFFB4A8),
    onPrimary = Color(0xFF5C1A12),
    primaryContainer = Color(0xFF8C2A1F),
    secondary = Color(0xFFA6C8EE),
    secondaryContainer = Color(0xFF173A5C),
    tertiary = Color(0xFF9AD5B4),
    tertiaryContainer = Color(0xFF1C5A40),
    background = Color(0xFF15171C),
    surface = Color(0xFF1B1E24),
    surfaceContainer = Color(0xFF22262D),
    surfaceContainerHigh = Color(0xFF2A2E36),
)

@Composable
fun HangulPenTheme(content: @Composable () -> Unit) {
    MaterialTheme(
        colorScheme = if (isSystemInDarkTheme()) Dark else Light,
        typography = Typography(),
        content = content,
    )
}
