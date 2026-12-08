package com.homeguard.app.ui.components

import androidx.compose.animation.core.animateFloatAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.gestures.detectDragGestures
import androidx.compose.foundation.gestures.detectTapGestures
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableFloatStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.Path
import androidx.compose.ui.graphics.PathEffect
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.DrawScope
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.input.pointer.pointerInput
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.homeguard.app.ui.theme.LabColors
import com.homeguard.app.ui.theme.MonoStyle
import kotlin.math.PI
import kotlin.math.cos
import kotlin.math.hypot
import kotlin.math.max
import kotlin.math.min
import kotlin.math.roundToInt
import kotlin.math.sin

private data class Vec3(val x: Float, val y: Float, val z: Float) {
    operator fun minus(o: Vec3) = Vec3(x - o.x, y - o.y, z - o.z)
}

private data class ProjectedPt(val x: Float, val y: Float, val depth: Float)

private fun rotX(v: Vec3, rad: Float): Vec3 {
    val c = cos(rad)
    val s = sin(rad)
    return Vec3(v.x, v.y * c - v.z * s, v.y * s + v.z * c)
}

private fun rotY(v: Vec3, rad: Float): Vec3 {
    val c = cos(rad)
    val s = sin(rad)
    return Vec3(v.x * c + v.z * s, v.y, -v.x * s + v.z * c)
}

private fun rotZ(v: Vec3, rad: Float): Vec3 {
    val c = cos(rad)
    val s = sin(rad)
    return Vec3(v.x * c - v.y * s, v.x * s + v.y * c, v.z)
}

private fun degToRad(deg: Float): Float = (deg * PI / 180.0).toFloat()

private fun addQuadBox(
    outFaces: MutableList<DoorFaceSpec>,
    verts: MutableList<Vec3>,
    x0: Float,
    x1: Float,
    y0: Float,
    y1: Float,
    z0: Float,
    z1: Float,
    baseColor: Color,
    strokeColor: Color,
    strokeWidthPx: Float,
    shadeFactor: Float = 1f
) {
    val startIdx = verts.size
    verts.add(Vec3(x0, y0, z0)) // 0
    verts.add(Vec3(x1, y0, z0)) // 1
    verts.add(Vec3(x1, y1, z0)) // 2
    verts.add(Vec3(x0, y1, z0)) // 3
    verts.add(Vec3(x0, y0, z1)) // 4
    verts.add(Vec3(x1, y0, z1)) // 5
    verts.add(Vec3(x1, y1, z1)) // 6
    verts.add(Vec3(x0, y1, z1)) // 7

    val quads = arrayOf(
        intArrayOf(4, 5, 6, 7),
        intArrayOf(1, 0, 3, 2),
        intArrayOf(0, 4, 7, 3),
        intArrayOf(5, 1, 2, 6),
        intArrayOf(3, 7, 6, 2),
        intArrayOf(0, 1, 5, 4)
    )
    quads.forEach { q ->
        outFaces.add(
            DoorFaceSpec(
                i0 = startIdx + q[0],
                i1 = startIdx + q[1],
                i2 = startIdx + q[2],
                i3 = startIdx + q[3],
                baseColor = baseColor,
                strokeColor = strokeColor,
                strokeWidthPx = strokeWidthPx,
                shadeFactor = shadeFactor
            )
        )
    }
}

private data class DoorFaceSpec(
    val i0: Int,
    val i1: Int,
    val i2: Int,
    val i3: Int,
    val baseColor: Color,
    val strokeColor: Color,
    val strokeWidthPx: Float,
    val shadeFactor: Float
)

@Composable
fun Door3DViewport(
    turnDeg: Double?,
    rollDeg: Double?,
    pitchDeg: Double?,
    imuStatus: String,
    calibrationPercent: Int,
    isDoorOpen: Boolean,
    modifier: Modifier = Modifier
) {
    var camYaw by remember { mutableFloatStateOf(0.56f) }
    var camPitch by remember { mutableFloatStateOf(0.38f) }

    val animTurn by animateFloatAsState(
        targetValue = (turnDeg ?: 0.0).coerceIn(-105.0, 105.0).toFloat(),
        animationSpec = tween(durationMillis = 220),
        label = "doorTurn3d"
    )
    val animRoll by animateFloatAsState(
        targetValue = (rollDeg ?: 0.0).coerceIn(-45.0, 45.0).toFloat(),
        animationSpec = tween(durationMillis = 220),
        label = "doorRoll3d"
    )
    val animPitch by animateFloatAsState(
        targetValue = (pitchDeg ?: 0.0).coerceIn(-45.0, 45.0).toFloat(),
        animationSpec = tween(durationMillis = 220),
        label = "doorPitch3d"
    )
    val dashEffect = remember { PathEffect.dashPathEffect(floatArrayOf(10f, 7f)) }
    val sharedPath = remember { Path() }

    Box(modifier = modifier) {
        Canvas(
            modifier = Modifier
                .fillMaxSize()
                .pointerInput(Unit) {
                    detectDragGestures { change, drag ->
                        change.consume()
                        camYaw += drag.x * 0.0085f
                        camPitch = (camPitch + drag.y * 0.0075f).coerceIn(-0.18f, 1.38f)
                    }
                }
                .pointerInput(Unit) {
                    detectTapGestures(
                        onDoubleTap = {
                            camYaw = 0.56f
                            camPitch = 0.38f
                        }
                    )
                }
        ) {
            val w = size.width
            val h = size.height
            if (w <= 1f || h <= 1f) return@Canvas
            val cx = w * 0.50f
            val cy = h * 0.56f
            val scale = min(w, h) * 1.18f
            val camDist = 4.25f

            fun toCamera(v: Vec3): Vec3 {
                val p = rotY(v, camYaw)
                return rotX(p, camPitch)
            }

            fun project(vCam: Vec3): ProjectedPt {
                val z = camDist + vCam.z
                val f = scale / max(0.65f, z)
                return ProjectedPt(cx + vCam.x * f, cy - vCam.y * f, z)
            }

            // Studio floor level & door dimensions (hinge anchored on left at x = -hx)
            val gY = -0.82f
            val doorW = 0.92f
            val doorH = 1.48f
            val doorThick = 0.075f
            val hingeX = -doorW * 0.5f

            // 1. Floor perspective drafting grid
            val gSpan = 1.40f
            val gStep = 0.35f
            val gridColor = Color(0xFF141619).copy(alpha = 0.08f)
            var g = -gSpan
            while (g <= gSpan + 0.001f) {
                val p1 = project(toCamera(Vec3(g, gY, -gSpan)))
                val p2 = project(toCamera(Vec3(g, gY, gSpan)))
                drawLine(gridColor, Offset(p1.x, p1.y), Offset(p2.x, p2.y), strokeWidth = 1.dp.toPx())

                val p3 = project(toCamera(Vec3(-gSpan, gY, g)))
                val p4 = project(toCamera(Vec3(gSpan, gY, g)))
                drawLine(gridColor, Offset(p3.x, p3.y), Offset(p4.x, p4.y), strokeWidth = 1.dp.toPx())
                g += gStep
            }

            // 2. Floor-plane ±15° threshold rays + swing sweep wedge around hinge
            val arcRadius = doorW * 1.04f
            listOf(-15f, 15f).forEach { deg ->
                val rad = degToRad(deg)
                val pOrigin = project(toCamera(Vec3(hingeX, gY + 0.004f, 0f)))
                val tipX = hingeX + arcRadius * cos(rad)
                val tipZ = arcRadius * sin(rad)
                val pTip = project(toCamera(Vec3(tipX, gY + 0.004f, tipZ)))
                drawLine(
                    color = LabColors.Vermilion.copy(alpha = 0.65f),
                    start = Offset(pOrigin.x, pOrigin.y),
                    end = Offset(pTip.x, pTip.y),
                    strokeWidth = 1.3.dp.toPx(),
                    pathEffect = dashEffect
                )
            }

            // Dotted arc spanning -15°..+15° on the floor
            sharedPath.reset()
            for (step in 0..18) {
                val deg = -15f + (30f * step / 18f)
                val rad = degToRad(deg)
                val pt = project(toCamera(Vec3(hingeX + arcRadius * cos(rad), gY + 0.004f, arcRadius * sin(rad))))
                if (step == 0) sharedPath.moveTo(pt.x, pt.y) else sharedPath.lineTo(pt.x, pt.y)
            }
            drawPath(
                path = sharedPath,
                color = LabColors.Vermilion.copy(alpha = 0.38f),
                style = Stroke(width = 1.2.dp.toPx(), pathEffect = dashEffect)
            )

            // Active shaded wedge on floor for current turn angle
            if (turnDeg != null && kotlin.math.abs(animTurn) > 0.4f) {
                sharedPath.reset()
                val hingeFloor = project(toCamera(Vec3(hingeX, gY + 0.003f, 0f)))
                sharedPath.moveTo(hingeFloor.x, hingeFloor.y)
                val steps = 16
                for (i in 0..steps) {
                    val deg = animTurn * i / steps
                    val rad = degToRad(deg)
                    val pt = project(
                        toCamera(
                            Vec3(
                                hingeX + doorW * cos(rad),
                                gY + 0.003f,
                                doorW * sin(rad)
                            )
                        )
                    )
                    sharedPath.lineTo(pt.x, pt.y)
                }
                sharedPath.close()
                drawPath(
                    path = sharedPath,
                    color = (if (isDoorOpen) LabColors.Vermilion else LabColors.Emerald).copy(alpha = 0.16f)
                )
            }

            // 3. Static 3D doorway frame (rendered behind/around hinge cleanly)
            val frameColor = Color(0xFFD6DAE0)
            val frameEdge = Color(0xFF39404A)
            val jambW = 0.085f
            val jambD = 0.13f
            val topY = gY + doorH + 0.05f
            val rightX = hingeX + doorW

            val frameVerts = mutableListOf<Vec3>()
            val frameFaces = mutableListOf<DoorFaceSpec>()
            // Left hinge pillar
            addQuadBox(
                frameFaces, frameVerts,
                hingeX - jambW, hingeX, gY, topY, -jambD * 0.5f, jambD * 0.5f,
                frameColor, frameEdge, 1.dp.toPx()
            )
            // Right strike pillar
            addQuadBox(
                frameFaces, frameVerts,
                rightX + 0.015f, rightX + 0.015f + jambW, gY, topY, -jambD * 0.5f, jambD * 0.5f,
                frameColor, frameEdge, 1.dp.toPx()
            )
            // Top lintel beam
            addQuadBox(
                frameFaces, frameVerts,
                hingeX - jambW, rightX + 0.015f + jambW, topY, topY + 0.085f, -jambD * 0.5f, jambD * 0.5f,
                frameColor, frameEdge, 1.dp.toPx()
            )

            // Draw doorway frame
            drawMesh(frameVerts.map(::toCamera), frameFaces, sharedPath, ::project)

            // 4. Transform function for hinged smart door (pivots around left hinge x = hingeX)
            val rollR = degToRad(animRoll)
            val pitchR = degToRad(animPitch)
            val turnR = degToRad(animTurn)

            fun transformDoorPoint(localOnHinge: Vec3): Vec3 {
                // localOnHinge: x in [0..doorW], y in [gY+0.01..gY+doorH], z in [-doorThick/2..doorThick/2]
                var p = rotZ(localOnHinge, rollR)
                p = rotX(p, pitchR)
                p = rotY(p, -turnR) // Y-axis swing around hinge
                val world = Vec3(hingeX + p.x, p.y, p.z)
                return toCamera(world)
            }

            // Floor contact shadow under door leaf
            val shadowPts = listOf(
                Vec3(0f, gY + 0.002f, -doorThick * 0.55f),
                Vec3(doorW, gY + 0.002f, -doorThick * 0.55f),
                Vec3(doorW, gY + 0.002f, doorThick * 0.55f),
                Vec3(0f, gY + 0.002f, doorThick * 0.55f)
            ).map { local ->
                var p = rotY(local, -turnR)
                project(toCamera(Vec3(hingeX + p.x, gY + 0.002f, p.z)))
            }
            sharedPath.reset()
            sharedPath.moveTo(shadowPts[0].x, shadowPts[0].y)
            sharedPath.lineTo(shadowPts[1].x, shadowPts[1].y)
            sharedPath.lineTo(shadowPts[2].x, shadowPts[2].y)
            sharedPath.lineTo(shadowPts[3].x, shadowPts[3].y)
            sharedPath.close()
            drawPath(sharedPath, color = Color(0xFF141619).copy(alpha = 0.14f))

            // 5. Smart Door Leaf + Smart Lock Assembly
            val doorLeafColor = when {
                turnDeg == null -> Color(0xFFE1E4DF)
                isDoorOpen -> Color(0xFFF6D4CE)
                else -> Color(0xFFE7EFEA)
            }
            val doorEdgeColor = when {
                turnDeg == null -> LabColors.InkMuted
                isDoorOpen -> LabColors.Vermilion
                else -> LabColors.Emerald
            }
            val doorVerts = mutableListOf<Vec3>()
            val doorFaces = mutableListOf<DoorFaceSpec>()

            // Main door leaf slab
            addQuadBox(
                doorFaces, doorVerts,
                0.005f, doorW - 0.005f,
                gY + 0.015f, gY + doorH,
                -doorThick * 0.5f, doorThick * 0.5f,
                doorLeafColor, doorEdgeColor, 1.35.dp.toPx()
            )
            // Smart lock escutcheon on strike side (front face)
            addQuadBox(
                doorFaces, doorVerts,
                doorW * 0.78f, doorW * 0.89f,
                gY + doorH * 0.36f, gY + doorH * 0.57f,
                doorThick * 0.5f, doorThick * 0.5f + 0.032f,
                Color(0xFF23272E), LabColors.InkPrimary, 1.dp.toPx()
            )
            // Horizontal lever handle
            addQuadBox(
                doorFaces, doorVerts,
                doorW * 0.67f, doorW * 0.85f,
                gY + doorH * 0.44f, gY + doorH * 0.485f,
                doorThick * 0.5f + 0.032f, doorThick * 0.5f + 0.068f,
                Color(0xFFB8BEC6), LabColors.InkPrimary, 0.9.dp.toPx()
            )

            drawMesh(doorVerts.map(::transformDoorPoint), doorFaces, sharedPath, ::project)

            // Recessed architectural molding inset & status LED on front face
            val insetPts = listOf(
                Vec3(doorW * 0.12f, gY + doorH * 0.12f, doorThick * 0.5f + 0.003f),
                Vec3(doorW * 0.68f, gY + doorH * 0.12f, doorThick * 0.5f + 0.003f),
                Vec3(doorW * 0.68f, gY + doorH * 0.88f, doorThick * 0.5f + 0.003f),
                Vec3(doorW * 0.12f, gY + doorH * 0.88f, doorThick * 0.5f + 0.003f)
            ).map { project(transformDoorPoint(it)) }
            sharedPath.reset()
            sharedPath.moveTo(insetPts[0].x, insetPts[0].y)
            sharedPath.lineTo(insetPts[1].x, insetPts[1].y)
            sharedPath.lineTo(insetPts[2].x, insetPts[2].y)
            sharedPath.lineTo(insetPts[3].x, insetPts[3].y)
            sharedPath.close()
            drawPath(
                path = sharedPath,
                color = doorEdgeColor.copy(alpha = 0.35f),
                style = Stroke(width = 1.dp.toPx())
            )

            // Status LED dot on smart lock plate
            val led2d = project(transformDoorPoint(Vec3(doorW * 0.835f, gY + doorH * 0.535f, doorThick * 0.5f + 0.035f)))
            drawCircle(
                color = when {
                    turnDeg == null -> LabColors.InkMuted
                    isDoorOpen -> LabColors.Vermilion
                    else -> LabColors.Emerald
                },
                radius = 3.2.dp.toPx(),
                center = Offset(led2d.x, led2d.y)
            )

            // Two brass/steel hinge barrels along left edge
            listOf(0.24f, 0.78f).forEach { ratio ->
                val hBot = project(toCamera(Vec3(hingeX, gY + doorH * ratio - 0.06f, 0f)))
                val hTop = project(toCamera(Vec3(hingeX, gY + doorH * ratio + 0.06f, 0f)))
                drawLine(
                    color = LabColors.InkPrimary,
                    start = Offset(hBot.x, hBot.y),
                    end = Offset(hTop.x, hTop.y),
                    strokeWidth = 3.2.dp.toPx(),
                    cap = StrokeCap.Round
                )
            }

            // 6. Bottom-left 3D Orientation Triad
            val triadOrigin = Offset(26.dp.toPx(), h - 24.dp.toPx())
            val triadLen = 18.dp.toPx()
            listOf(
                Vec3(1f, 0f, 0f) to LabColors.Vermilion,
                Vec3(0f, 1f, 0f) to LabColors.Emerald,
                Vec3(0f, 0f, 1f) to LabColors.Cobalt
            ).forEach { (vec, col) ->
                var p = rotZ(vec, rollR)
                p = rotX(p, pitchR)
                p = rotY(p, -turnR)
                p = toCamera(p)
                drawLine(
                    color = col,
                    start = triadOrigin,
                    end = Offset(triadOrigin.x + p.x * triadLen, triadOrigin.y - p.y * triadLen),
                    strokeWidth = 1.7.dp.toPx(),
                    cap = StrokeCap.Round
                )
            }

            // 7. Calibration ring overlay when calibrating
            if (imuStatus == "calibrating") {
                val r = min(w, h) * 0.28f
                val pct = (calibrationPercent.coerceIn(0, 100)) / 100f
                drawArc(
                    color = LabColors.Cobalt.copy(alpha = 0.8f),
                    startAngle = -90f,
                    sweepAngle = 360f * pct,
                    useCenter = false,
                    topLeft = Offset(cx - r, h * 0.48f - r),
                    size = Size(r * 2, r * 2),
                    style = Stroke(width = 2.6.dp.toPx(), cap = StrokeCap.Round)
                )
            }
        }

        // Camera angle quick-switch pills (top-right)
        Row(
            modifier = Modifier
                .align(Alignment.TopEnd)
                .padding(8.dp),
            horizontalArrangement = Arrangement.spacedBy(5.dp)
        ) {
            val isTopView = camPitch > 1.0f
            CameraPresetChip(
                label = "3D",
                active = !isTopView,
                onClick = {
                    camYaw = 0.56f
                    camPitch = 0.38f
                }
            )
            CameraPresetChip(
                label = "俯视",
                active = isTopView,
                onClick = {
                    camYaw = 0.0f
                    camPitch = 1.32f
                }
            )
        }

        // Status / Hint badge bottom-right
        val hintText = when {
            imuStatus == "unavailable" -> "MPU6050 UNAVAILABLE"
            imuStatus == "calibrating" -> "零偏校准中 $calibrationPercent%"
            turnDeg == null -> "等待门角参考零点"
            else -> "${"%+.1f°".format(turnDeg)} · 拖曳换视角"
        }
        val hintColor = when {
            imuStatus == "unavailable" -> LabColors.Vermilion
            imuStatus == "calibrating" -> LabColors.Cobalt
            else -> LabColors.InkSecondary
        }
        Text(
            text = hintText,
            style = MonoStyle.copy(fontSize = 10.sp, fontWeight = FontWeight.Medium),
            color = hintColor,
            modifier = Modifier
                .align(Alignment.BottomEnd)
                .padding(horizontal = 10.dp, vertical = 7.dp)
        )
    }
}

@Composable
private fun CameraPresetChip(
    label: String,
    active: Boolean,
    onClick: () -> Unit
) {
    val shape = RoundedCornerShape(7.dp)
    Box(
        modifier = Modifier
            .clip(shape)
            .background(if (active) LabColors.InkPrimary else LabColors.Surface.copy(alpha = 0.88f))
            .border(1.dp, if (active) LabColors.InkPrimary else LabColors.Hairline, shape)
            .clickable(onClick = onClick)
            .padding(horizontal = 8.dp, vertical = 4.dp)
    ) {
        Text(
            text = label,
            style = MonoStyle.copy(fontSize = 10.sp, fontWeight = FontWeight.SemiBold),
            color = if (active) Color.White else LabColors.InkSecondary
        )
    }
}

private fun DrawScope.drawMesh(
    vertsCam: List<Vec3>,
    faces: List<DoorFaceSpec>,
    sharedPath: Path,
    project: (Vec3) -> ProjectedPt
) {
    val verts2d = vertsCam.map(project)
    val sorted = faces.sortedByDescending { f ->
        (vertsCam[f.i0].z + vertsCam[f.i1].z + vertsCam[f.i2].z + vertsCam[f.i3].z) * 0.25f
    }
    for (f in sorted) {
        val a = vertsCam[f.i0]
        val b = vertsCam[f.i1]
        val c = vertsCam[f.i2]
        val u = b - a
        val v = c - a
        val nx = u.y * v.z - u.z * v.y
        val ny = u.z * v.x - u.x * v.z
        val nz = u.x * v.y - u.y * v.x
        val len = hypot(hypot(nx, ny), nz).coerceAtLeast(1e-4f)
        val light = ((-nx * 0.35f + ny * 0.62f - nz * 0.70f) / len).coerceIn(-0.4f, 1.0f)
        val shade = (0.76f + light * 0.24f) * f.shadeFactor

        val r = (f.baseColor.red * shade).coerceIn(0f, 1f)
        val g = (f.baseColor.green * shade).coerceIn(0f, 1f)
        val bl = (f.baseColor.blue * shade).coerceIn(0f, 1f)
        val fillCol = Color(r, g, bl, f.baseColor.alpha)

        val p0 = verts2d[f.i0]
        val p1 = verts2d[f.i1]
        val p2 = verts2d[f.i2]
        val p3 = verts2d[f.i3]
        sharedPath.reset()
        sharedPath.moveTo(p0.x, p0.y)
        sharedPath.lineTo(p1.x, p1.y)
        sharedPath.lineTo(p2.x, p2.y)
        sharedPath.lineTo(p3.x, p3.y)
        sharedPath.close()
        drawPath(sharedPath, color = fillCol)
        drawPath(sharedPath, color = f.strokeColor, style = Stroke(width = f.strokeWidthPx))
    }
}
