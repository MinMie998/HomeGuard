package com.homeguard.app.ui.theme

import androidx.compose.material3.MaterialTheme
import androidx.compose.material3.Typography
import androidx.compose.material3.lightColorScheme
import androidx.compose.runtime.Composable
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.TextStyle
import androidx.compose.ui.text.font.FontFamily
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.sp

object LabColors {
    val ChassisBg = Color(0xFFEAECE7)
    val DraftingBg = Color(0xFFF3F4F0)
    val Surface = Color(0xFFFFFFFF)
    val SurfaceAlt = Color(0xFFF6F7F4)
    val Hairline = Color(0xFFD5D8D1)
    val HairlineSoft = Color(0xFFE4E6E0)

    val InkPrimary = Color(0xFF141619)
    val InkSecondary = Color(0xFF5A6068)
    val InkMuted = Color(0xFF8A9099)

    val Vermilion = Color(0xFFE03A24)
    val VermilionSoft = Color(0x1AE03A24)
    val Emerald = Color(0xFF0D9468)
    val EmeraldSoft = Color(0x1C0D9468)
    val Amber = Color(0xFFD97706)
    val AmberSoft = Color(0x1FD97706)
    val Cobalt = Color(0xFF2563EB)
    val CobaltSoft = Color(0x1A2563EB)

    val CardAluminumTop = Color(0xFFFCFCFA)
    val CardAluminumBottom = Color(0xFFECEEE8)
    val ChipGold = Color(0xFFCBB279)
    val ChipGoldDark = Color(0xFF8C7748)
}

private val PrecisionLightColorScheme = lightColorScheme(
    primary = LabColors.InkPrimary,
    onPrimary = Color.White,
    secondary = LabColors.Emerald,
    onSecondary = Color.White,
    tertiary = LabColors.Cobalt,
    background = LabColors.DraftingBg,
    onBackground = LabColors.InkPrimary,
    surface = LabColors.Surface,
    onSurface = LabColors.InkPrimary,
    surfaceVariant = LabColors.SurfaceAlt,
    onSurfaceVariant = LabColors.InkSecondary,
    outline = LabColors.Hairline,
    outlineVariant = LabColors.HairlineSoft,
    error = LabColors.Vermilion,
    onError = Color.White
)

val LabTypography = Typography(
    titleLarge = TextStyle(
        fontFamily = FontFamily.SansSerif,
        fontWeight = FontWeight.SemiBold,
        fontSize = 20.sp,
        letterSpacing = (-0.4).sp,
        color = LabColors.InkPrimary
    ),
    titleMedium = TextStyle(
        fontFamily = FontFamily.SansSerif,
        fontWeight = FontWeight.SemiBold,
        fontSize = 15.sp,
        letterSpacing = (-0.2).sp,
        color = LabColors.InkPrimary
    ),
    bodyMedium = TextStyle(
        fontFamily = FontFamily.SansSerif,
        fontWeight = FontWeight.Normal,
        fontSize = 13.sp,
        lineHeight = 19.sp,
        color = LabColors.InkPrimary
    ),
    labelMedium = TextStyle(
        fontFamily = FontFamily.SansSerif,
        fontWeight = FontWeight.Medium,
        fontSize = 11.sp,
        letterSpacing = 0.4.sp,
        color = LabColors.InkSecondary
    )
)

val MonoStyle = TextStyle(
    fontFamily = FontFamily.Monospace,
    fontFeatureSettings = "tnum"
)

@Composable
fun HomeGuardTheme(content: @Composable () -> Unit) {
    MaterialTheme(
        colorScheme = PrecisionLightColorScheme,
        typography = LabTypography,
        content = content
    )
}
