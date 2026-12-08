package com.homeguard.app.ui.components

import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.Image
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.BoxWithConstraints
import androidx.compose.foundation.layout.aspectRatio
import androidx.compose.foundation.layout.fillMaxHeight
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.remember
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.layout.ContentScale
import androidx.compose.ui.res.painterResource
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.homeguard.app.R
import com.homeguard.app.ui.theme.LabColors
import com.homeguard.app.ui.theme.MonoStyle
import kotlin.math.PI
import kotlin.math.abs
import kotlin.math.cos
import kotlin.math.sin

private object EntrywayCoords {
    // Normalized to the 224x224 entryway plate at (8, 48) from build_preview.py
    const val HINGE_X = 170.8f / 224f
    const val LEFT_X = 96.1f / 224f
    const val TOP_Y = 54.6f / 224f
    const val BOT_Y = 178.5f / 224f

    const val VOID_LEFT = 96f / 224f
    const val VOID_TOP = 55f / 224f
    const val VOID_RIGHT = 171f / 224f
    const val VOID_BOT = 179f / 224f

    const val READER_L = 183f / 224f
    const val READER_T = 80f / 224f
    const val READER_R = 201f / 224f
    const val READER_B = 107f / 224f
}

@Composable
fun EntrywayDoorViewport(
    turnDeg: Double?,
    imuStatus: String,
    calibrationPercent: Int,
    isDoorOpen: Boolean,
    stmConnected: Boolean,
    modifier: Modifier = Modifier
) {
    val rawAbsAngle = abs(turnDeg ?: 0.0).coerceIn(0.0, 82.0).toFloat()
    val animAngle by animateFloatAsState(
        targetValue = rawAbsAngle,
        animationSpec = tween(durationMillis = 220),
        label = "entrywayDoorAngle"
    )
    val sharedPath = remember { Path() }

    BoxWithConstraints(
        modifier = modifier.background(Color(0xFF182127)),
        contentAlignment = Alignment.Center
    ) {
        val squareMod = if (maxWidth >= maxHeight) {
            Modifier.fillMaxHeight().aspectRatio(1f)
        } else {
            Modifier.fillMaxSize()
        }

        Box(modifier = squareMod) {
            Image(
                painter = painterResource(id = R.drawable.bg_entryway),
                contentDescription = "Warm Entryway Scene",
                contentScale = ContentScale.Crop,
                modifier = Modifier.fillMaxSize()
            )

            Canvas(modifier = Modifier.fillMaxSize()) {
                val w = size.width
                val h = size.height
                if (w <= 1f || h <= 1f) return@Canvas

                fun pt(nx: Float, ny: Float) = Offset(nx * w, ny * h)

                val rad = animAngle * PI.toFloat() / 180f
                val swing = sin(rad)
                val hingeX = EntrywayCoords.HINGE_X
                val left = hingeX - (hingeX - EntrywayCoords.LEFT_X) * cos(rad)
                val freeTop = EntrywayCoords.TOP_Y + (4f / 224f) * swing
                val freeBot = EntrywayCoords.BOT_Y + (16f / 224f) * swing

                fun vertex(u: Float, v: Float): Offset {
                    val x = left + (hingeX - left) * u
                    val top = freeTop + (EntrywayCoords.TOP_Y - freeTop) * u
                    val bot = freeBot + (EntrywayCoords.BOT_Y - freeBot) * u
                    return pt(x, top + (bot - top) * v)
                }

                // 1. Red alarm light spill inside doorway & onto entryway floor
                if (isDoorOpen) {
                    val vl = EntrywayCoords.VOID_LEFT * w
                    val vt = EntrywayCoords.VOID_TOP * h
                    val vr = EntrywayCoords.VOID_RIGHT * w
                    val vb = EntrywayCoords.VOID_BOT * h
                    drawRect(
                        brush = Brush.radialGradient(
                            colors = listOf(
                                Color(0xCCDF2E18),
                                Color(0x70C42814),
                                Color(0x00C42814)
                            ),
                            center = Offset((vl + vr) * 0.5f, (vt + vb) * 0.55f),
                            radius = (vr - vl) * 1.15f
                        ),
                        topLeft = Offset(vl - 0.03f * w, vt - 0.03f * h),
                        size = Size((vr - vl) + 0.06f * w, (vb - vt) + 0.06f * h)
                    )
                    if (animAngle > 0.5f) {
                        val reach = (13f / 224f) * swing
                        drawQuad(
                            sharedPath,
                            pt(98f / 224f, 177f / 224f),
                            pt(170f / 224f, 177f / 224f),
                            pt(169f / 224f - reach, 181f / 224f + reach),
                            pt(98f / 224f - reach, 182f / 224f + reach),
                            Color(0x66D6321C)
                        )
                    }
                }

                // 2. Dynamic floor cast shadow when swung open
                if (swing > 0.01f) {
                    val v01 = vertex(0f, 1f)
                    val v11 = vertex(1f, 1f)
                    val s2 = pt(hingeX - (3f / 224f) * swing, EntrywayCoords.BOT_Y + (18f / 224f) * swing)
                    val s3 = pt(left - (14f / 224f) * swing, freeBot + (5f / 224f) * swing)
                    drawQuad(sharedPath, v01, v11, s2, s3, Color(0x660A0C0F))
                }

                // 3. Coral doorframe highlight on alarm
                if (isDoorOpen) {
                    sharedPath.reset()
                    val f0 = pt(95.8f / 224f, 179.2f / 224f)
                    val f1 = pt(95.8f / 224f, 54.4f / 224f)
                    val f2 = pt(171.2f / 224f, 54.4f / 224f)
                    val f3 = pt(171.2f / 224f, 179.2f / 224f)
                    sharedPath.moveTo(f0.x, f0.y)
                    sharedPath.lineTo(f1.x, f1.y)
                    sharedPath.lineTo(f2.x, f2.y)
                    sharedPath.lineTo(f3.x, f3.y)
                    drawPath(sharedPath, color = Color(0xFFE45C44), style = Stroke(width = 1.6.dp.toPx()))
                }

                // 4. Door slab 3D thickness (top & free-edge faces) when open
                if (swing > 0.01f) {
                    val thick = (3.0f / 224f) * swing
                    val topEdgeColor = if (isDoorOpen) Color(0xFF703C2E) else Color(0xFF514C40)
                    drawQuad(
                        sharedPath,
                        pt(left - thick, freeTop - thick),
                        pt(hingeX, EntrywayCoords.TOP_Y - thick),
                        vertex(1f, 0f),
                        vertex(0f, 0f),
                        topEdgeColor
                    )
                    drawQuad(
                        sharedPath,
                        pt(left - thick, freeTop - thick),
                        vertex(0f, 0f),
                        vertex(0f, 1f),
                        pt(left - thick, freeBot - thick),
                        Color(0xFF342C29)
                    )
                }

                // 5. Layered beveled door face + twin recessed architectural Shaker panels
                fun drawDoorRect(x0: Float, y0: Float, x1: Float, y1: Float, col: Color) {
                    drawQuad(
                        sharedPath,
                        vertex(x0, y0),
                        vertex(x1, y0),
                        vertex(x1, y1),
                        vertex(x0, y1),
                        col
                    )
                }

                drawDoorRect(0f, 0f, 1f, 1f, Color(0xFF1C1F21))
                drawDoorRect(0.023f, 0.011f, 0.975f, 0.987f, Color(0xFF353737))
                drawDoorRect(0.050f, 0.026f, 0.950f, 0.974f, Color(0xFF292B2C))

                listOf(0.10f to 0.48f, 0.54f to 0.90f).forEach { (upper, lower) ->
                    drawDoorRect(0.12f, upper, 0.87f, lower, Color(0xFF1A1D1F))
                    drawDoorRect(0.140f, upper + 0.014f, 0.86f, lower - 0.007f, Color(0xFF3E3F3D))
                    drawDoorRect(0.166f, upper + 0.021f, 0.836f, lower - 0.018f, Color(0xFF2E3031))
                }

                // 6. Warm brass doorknob with specular highlight
                val knobCenter = vertex(0.15f, 0.515f)
                val knobR = (2.5f / 224f) * w
                drawCircle(color = Color(0xFF9A6534), radius = knobR, center = knobCenter)
                drawCircle(
                    color = Color(0xFFEAB66E),
                    radius = knobR * 0.46f,
                    center = Offset(knobCenter.x - knobR * 0.32f, knobCenter.y - knobR * 0.34f)
                )

                // 7. Wall-mounted RFID reader beside doorway
                val rl = EntrywayCoords.READER_L * w
                val rt = EntrywayCoords.READER_T * h
                val rr = EntrywayCoords.READER_R * w
                val rb = EntrywayCoords.READER_B * h
                val rW = rr - rl
                val rH = rb - rt
                drawRoundRect(
                    color = Color(0xFF31261F),
                    topLeft = Offset(rl, rt),
                    size = Size(rW, rH),
                    cornerRadius = CornerRadius(3.dp.toPx(), 3.dp.toPx())
                )
                drawRoundRect(
                    color = Color(0xFF1D2222),
                    topLeft = Offset(rl + rW * 0.06f, rt + rH * 0.03f),
                    size = Size(rW * 0.88f, rH * 0.92f),
                    cornerRadius = CornerRadius(2.5.dp.toPx(), 2.5.dp.toPx())
                )
                drawRoundRect(
                    color = Color(0xFFA4AEA0),
                    topLeft = Offset(rl + rW * 0.22f, rt + rH * 0.24f),
                    size = Size(rW * 0.56f, rH * 0.22f),
                    cornerRadius = CornerRadius(1.dp.toPx(), 1.dp.toPx())
                )
                val ledColor = when {
                    isDoorOpen -> LabColors.Vermilion
                    stmConnected -> Color(0xFF9FDC7D)
                    else -> Color(0xFF757D71)
                }
                val ledCenter = Offset(rl + rW * 0.50f, rt + rH * 0.72f)
                if (stmConnected || isDoorOpen) {
                    drawCircle(
                        color = ledColor.copy(alpha = 0.28f),
                        radius = 4.5.dp.toPx(),
                        center = ledCenter
                    )
                }
                drawCircle(
                    color = ledColor,
                    radius = 2.dp.toPx(),
                    center = ledCenter
                )
            }
        }

        // Bottom-left compact live badge over the warm scene
        val badgeText = when {
            !stmConnected -> "STM32 离线"
            imuStatus == "unavailable" -> "MPU6050 不可用"
            imuStatus == "calibrating" -> "零偏校准中 $calibrationPercent%"
            turnDeg == null -> "等待门角参考零点"
            isDoorOpen -> "破门告警 · ${"%+.1f°".format(turnDeg)}"
            else -> "门已闭合 · ${"%+.1f°".format(turnDeg)}"
        }
        val badgeColor = when {
            isDoorOpen || imuStatus == "unavailable" -> Color(0xFFFFB4A5)
            imuStatus == "calibrating" -> Color(0xFFFFD580)
            stmConnected -> Color(0xFFCFE5A5)
            else -> Color(0xFFB0BFB8)
        }
        Box(
            modifier = Modifier
                .align(Alignment.BottomStart)
                .padding(8.dp)
                .clip(RoundedCornerShape(8.dp))
                .background(Color(0xBF111B20))
                .border(1.dp, Color(0x40FFFFFF), RoundedCornerShape(8.dp))
                .padding(horizontal = 9.dp, vertical = 4.dp)
        ) {
            Text(
                text = badgeText,
                style = MonoStyle.copy(fontSize = 10.sp, fontWeight = FontWeight.SemiBold),
                color = badgeColor
            )
        }
    }
}

private fun DrawScope.drawQuad(
    sharedPath: Path,
    p0: Offset,
    p1: Offset,
    p2: Offset,
    p3: Offset,
    color: Color
) {
    sharedPath.reset()
    sharedPath.moveTo(p0.x, p0.y)
    sharedPath.lineTo(p1.x, p1.y)
    sharedPath.lineTo(p2.x, p2.y)
    sharedPath.lineTo(p3.x, p3.y)
    sharedPath.close()
    drawPath(sharedPath, color = color)
}
