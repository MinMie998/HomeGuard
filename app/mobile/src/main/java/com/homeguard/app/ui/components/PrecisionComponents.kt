package com.homeguard.app.ui.components

import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.ColumnScope
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.AlertDialog
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.OutlinedTextField
import androidx.compose.material3.OutlinedTextFieldDefaults
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.material3.TextButton
import androidx.compose.runtime.Composable
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.Dp
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.homeguard.app.nfc.VirtualCard
import com.homeguard.app.nfc.VirtualCardType
import com.homeguard.app.ui.theme.LabColors
import com.homeguard.app.ui.theme.MonoStyle

@Composable
fun LabPanel(
    modifier: Modifier = Modifier,
    title: String? = null,
    subtitle: String? = null,
    trailing: (@Composable () -> Unit)? = null,
    content: @Composable ColumnScope.() -> Unit
) {
    Surface(
        modifier = modifier.fillMaxWidth(),
        shape = RoundedCornerShape(14.dp),
        color = LabColors.Surface,
        border = BorderStroke(1.dp, LabColors.Hairline),
        shadowElevation = 0.dp
    ) {
        Column(modifier = Modifier.padding(14.dp)) {
            if (title != null || trailing != null) {
                Row(
                    modifier = Modifier.fillMaxWidth(),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.SpaceBetween
                ) {
                    Column(modifier = Modifier.weight(1f)) {
                        if (title != null) {
                            Text(
                                text = title,
                                fontSize = 13.sp,
                                fontWeight = FontWeight.SemiBold,
                                color = LabColors.InkPrimary
                            )
                        }
                        if (subtitle != null) {
                            Text(
                                text = subtitle,
                                fontSize = 11.sp,
                                color = LabColors.InkMuted
                            )
                        }
                    }
                    if (trailing != null) {
                        Spacer(modifier = Modifier.width(8.dp))
                        trailing()
                    }
                }
                Spacer(modifier = Modifier.height(10.dp))
            }
            content()
        }
    }
}

@Composable
fun StatusPill(
    text: String,
    accent: Color,
    softBg: Color,
    modifier: Modifier = Modifier,
    showDot: Boolean = true,
    onClick: (() -> Unit)? = null
) {
    val shape = RoundedCornerShape(999.dp)
    Row(
        modifier = modifier
            .clip(shape)
            .background(softBg)
            .border(1.dp, accent.copy(alpha = 0.28f), shape)
            .then(if (onClick != null) Modifier.clickable(onClick = onClick) else Modifier)
            .padding(horizontal = 10.dp, vertical = 5.dp),
        verticalAlignment = Alignment.CenterVertically
    ) {
        if (showDot) {
            Box(
                modifier = Modifier
                    .size(6.dp)
                    .clip(CircleShape)
                    .background(accent)
            )
            Spacer(modifier = Modifier.width(6.dp))
        }
        Text(
            text = text,
            fontSize = 11.sp,
            fontWeight = FontWeight.SemiBold,
            color = accent
        )
    }
}

@Composable
fun SegmentedBar(
    options: List<String>,
    selectedIndex: Int,
    onSelect: (Int) -> Unit,
    modifier: Modifier = Modifier
) {
    Row(
        modifier = modifier
            .fillMaxWidth()
            .clip(RoundedCornerShape(10.dp))
            .background(LabColors.ChassisBg)
            .border(1.dp, LabColors.Hairline, RoundedCornerShape(10.dp))
            .padding(3.dp),
        horizontalArrangement = Arrangement.spacedBy(3.dp)
    ) {
        options.forEachIndexed { index, label ->
            val selected = index == selectedIndex
            Box(
                modifier = Modifier
                    .weight(1f)
                    .clip(RoundedCornerShape(7.dp))
                    .background(if (selected) LabColors.Surface else Color.Transparent)
                    .then(
                        if (selected) {
                            Modifier.border(1.dp, LabColors.Hairline, RoundedCornerShape(7.dp))
                        } else {
                            Modifier
                        }
                    )
                    .clickable { onSelect(index) }
                    .padding(vertical = 8.dp),
                contentAlignment = Alignment.Center
            ) {
                Text(
                    text = label,
                    fontSize = 12.sp,
                    fontWeight = if (selected) FontWeight.SemiBold else FontWeight.Medium,
                    color = if (selected) LabColors.InkPrimary else LabColors.InkSecondary
                )
            }
        }
    }
}

@Composable
fun TabIconCanvas(
    kind: String,
    tint: Color,
    size: Dp = 20.dp
) {
    Canvas(modifier = Modifier.size(size)) {
        val w = this.size.width
        val h = this.size.height
        val stroke = Stroke(width = w * 0.085f, cap = StrokeCap.Round)
        when (kind) {
            "nfc" -> {
                // Card outline + NFC wave arcs
                drawRoundRect(
                    color = tint,
                    topLeft = Offset(w * 0.1f, h * 0.22f),
                    size = Size(w * 0.8f, h * 0.56f),
                    cornerRadius = CornerRadius(w * 0.12f, w * 0.12f),
                    style = stroke
                )
                drawArc(
                    color = tint,
                    startAngle = -45f,
                    sweepAngle = 90f,
                    useCenter = false,
                    topLeft = Offset(w * 0.34f, h * 0.35f),
                    size = Size(w * 0.3f, h * 0.3f),
                    style = stroke
                )
                drawArc(
                    color = tint,
                    startAngle = -45f,
                    sweepAngle = 90f,
                    useCenter = false,
                    topLeft = Offset(w * 0.26f, h * 0.28f),
                    size = Size(w * 0.46f, h * 0.44f),
                    style = stroke
                )
            }
            "monitor" -> {
                // Radar / gauge arc + needle
                drawArc(
                    color = tint,
                    startAngle = 150f,
                    sweepAngle = 240f,
                    useCenter = false,
                    topLeft = Offset(w * 0.12f, h * 0.12f),
                    size = Size(w * 0.76f, h * 0.76f),
                    style = stroke
                )
                drawLine(
                    color = tint,
                    start = Offset(w * 0.5f, h * 0.52f),
                    end = Offset(w * 0.72f, h * 0.3f),
                    strokeWidth = w * 0.09f,
                    cap = StrokeCap.Round
                )
                drawCircle(
                    color = tint,
                    radius = w * 0.07f,
                    center = Offset(w * 0.5f, h * 0.52f)
                )
            }
            else -> {
                // Terminal / diagnostics box >_
                drawRoundRect(
                    color = tint,
                    topLeft = Offset(w * 0.12f, h * 0.16f),
                    size = Size(w * 0.76f, h * 0.68f),
                    cornerRadius = CornerRadius(w * 0.12f, w * 0.12f),
                    style = stroke
                )
                drawLine(
                    color = tint,
                    start = Offset(w * 0.28f, h * 0.4f),
                    end = Offset(w * 0.42f, h * 0.52f),
                    strokeWidth = w * 0.085f,
                    cap = StrokeCap.Round
                )
                drawLine(
                    color = tint,
                    start = Offset(w * 0.42f, h * 0.52f),
                    end = Offset(w * 0.28f, h * 0.64f),
                    strokeWidth = w * 0.085f,
                    cap = StrokeCap.Round
                )
                drawLine(
                    color = tint,
                    start = Offset(w * 0.50f, h * 0.62f),
                    end = Offset(w * 0.72f, h * 0.62f),
                    strokeWidth = w * 0.085f,
                    cap = StrokeCap.Round
                )
            }
        }
    }
}

@Composable
fun CardEditorDialog(
    initialCard: VirtualCard?,
    canDelete: Boolean,
    onDismiss: () -> Unit,
    onSave: (name: String, uidHex: String, type: VirtualCardType) -> Unit,
    onDelete: (() -> Unit)? = null
) {
    var name by remember(initialCard) { mutableStateOf(initialCard?.name ?: "") }
    var uidInput by remember(initialCard) {
        mutableStateOf(initialCard?.uidHex ?: VirtualCard.randomUidHex())
    }
    var selectedType by remember(initialCard) {
        mutableStateOf(initialCard?.cardType ?: VirtualCardType.OWNER)
    }

    val normalizedUid = VirtualCard.normalizeUidHex(uidInput)
    val isUidValid = VirtualCard.isValidUidHex(normalizedUid)

    AlertDialog(
        onDismissRequest = onDismiss,
        containerColor = LabColors.Surface,
        shape = RoundedCornerShape(16.dp),
        title = {
            Text(
                text = if (initialCard == null) "新增虚拟门禁卡" else "编辑门禁卡",
                fontWeight = FontWeight.SemiBold,
                fontSize = 16.sp,
                color = LabColors.InkPrimary
            )
        },
        text = {
            Column(verticalArrangement = Arrangement.spacedBy(10.dp)) {
                OutlinedTextField(
                    value = name,
                    onValueChange = { if (it.length <= 20) name = it },
                    label = { Text("卡片名称") },
                    placeholder = { Text("例如：实验室主卡") },
                    singleLine = true,
                    modifier = Modifier.fillMaxWidth(),
                    colors = OutlinedTextFieldDefaults.colors(
                        focusedBorderColor = LabColors.InkPrimary,
                        unfocusedBorderColor = LabColors.Hairline
                    )
                )

                Row(
                    modifier = Modifier.fillMaxWidth(),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.spacedBy(8.dp)
                ) {
                    OutlinedTextField(
                        value = uidInput,
                        onValueChange = { raw ->
                            val filtered = VirtualCard.normalizeUidHex(raw).take(8)
                            uidInput = filtered
                        },
                        label = { Text("4 字节 UID (Hex)") },
                        placeholder = { Text("A1B2C301") },
                        textStyle = MonoStyle.copy(fontSize = 14.sp),
                        singleLine = true,
                        isError = !isUidValid,
                        modifier = Modifier.weight(1f),
                        colors = OutlinedTextFieldDefaults.colors(
                            focusedBorderColor = LabColors.InkPrimary,
                            unfocusedBorderColor = LabColors.Hairline
                        )
                    )
                    OutlinedButton(
                        onClick = { uidInput = VirtualCard.randomUidHex() },
                        border = BorderStroke(1.dp, LabColors.Hairline),
                        shape = RoundedCornerShape(10.dp)
                    ) {
                        Text("随机", fontSize = 12.sp, color = LabColors.InkPrimary)
                    }
                }

                Text(
                    text = if (isUidValid) {
                        "将发送至 RC522：${normalizedUid.chunked(2).joinToString(" ")}"
                    } else {
                        "请输入 8 位十六进制字符（0-9, A-F）"
                    },
                    style = MonoStyle.copy(fontSize = 11.sp),
                    color = if (isUidValid) LabColors.InkSecondary else LabColors.Vermilion
                )

                Text(
                    text = "卡片身份标签",
                    fontSize = 12.sp,
                    fontWeight = FontWeight.Medium,
                    color = LabColors.InkSecondary
                )

                Column(verticalArrangement = Arrangement.spacedBy(6.dp)) {
                    VirtualCardType.entries.chunked(2).forEach { rowTypes ->
                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            horizontalArrangement = Arrangement.spacedBy(6.dp)
                        ) {
                            rowTypes.forEach { t ->
                                val active = t == selectedType
                                val accent = when (t) {
                                    VirtualCardType.OWNER -> LabColors.Emerald
                                    VirtualCardType.BACKUP -> LabColors.Cobalt
                                    VirtualCardType.GUEST -> LabColors.Amber
                                    VirtualCardType.UNREGISTERED -> LabColors.Vermilion
                                }
                                Box(
                                    modifier = Modifier
                                        .weight(1f)
                                        .clip(RoundedCornerShape(8.dp))
                                        .background(if (active) accent.copy(alpha = 0.12f) else LabColors.SurfaceAlt)
                                        .border(
                                            1.dp,
                                            if (active) accent else LabColors.Hairline,
                                            RoundedCornerShape(8.dp)
                                        )
                                        .clickable { selectedType = t }
                                        .padding(vertical = 8.dp, horizontal = 6.dp),
                                    contentAlignment = Alignment.Center
                                ) {
                                    Text(
                                        text = t.label,
                                        fontSize = 11.sp,
                                        fontWeight = if (active) FontWeight.SemiBold else FontWeight.Normal,
                                        color = if (active) accent else LabColors.InkSecondary
                                    )
                                }
                            }
                        }
                    }
                }
            }
        },
        confirmButton = {
            Button(
                onClick = { onSave(name, normalizedUid, selectedType) },
                enabled = isUidValid,
                colors = ButtonDefaults.buttonColors(containerColor = LabColors.InkPrimary)
            ) {
                Text("保存")
            }
        },
        dismissButton = {
            Row(horizontalArrangement = Arrangement.spacedBy(4.dp)) {
                if (initialCard != null && canDelete && onDelete != null) {
                    TextButton(onClick = onDelete) {
                        Text("删除", color = LabColors.Vermilion)
                    }
                }
                TextButton(onClick = onDismiss) {
                    Text("取消", color = LabColors.InkSecondary)
                }
            }
        }
    )
}
