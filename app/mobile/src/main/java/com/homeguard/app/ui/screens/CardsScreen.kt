package com.homeguard.app.ui.screens

import androidx.compose.animation.animateColorAsState
import androidx.compose.animation.core.tween
import androidx.compose.foundation.BorderStroke
import androidx.compose.foundation.Canvas
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.PaddingValues
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.size
import androidx.compose.foundation.layout.width
import androidx.compose.foundation.pager.HorizontalPager
import androidx.compose.foundation.pager.rememberPagerState
import androidx.compose.foundation.rememberScrollState
import androidx.compose.foundation.shape.CircleShape
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.foundation.verticalScroll
import androidx.compose.material3.Button
import androidx.compose.material3.ButtonDefaults
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.OutlinedButton
import androidx.compose.material3.Surface
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.remember
import androidx.compose.runtime.rememberCoroutineScope
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.geometry.CornerRadius
import androidx.compose.ui.geometry.Offset
import androidx.compose.ui.geometry.Size
import androidx.compose.ui.graphics.Brush
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.graphics.StrokeCap
import androidx.compose.ui.graphics.drawscope.Stroke
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.homeguard.app.nfc.ApduLogEntry
import com.homeguard.app.nfc.ApduProtocol
import com.homeguard.app.nfc.TapFeedbackEvent
import com.homeguard.app.nfc.VirtualCard
import com.homeguard.app.nfc.VirtualCardType
import com.homeguard.app.ui.components.CardEditorDialog
import com.homeguard.app.ui.components.LabPanel
import com.homeguard.app.ui.components.StatusPill
import com.homeguard.app.ui.theme.LabColors
import com.homeguard.app.ui.theme.MonoStyle
import kotlinx.coroutines.delay
import kotlinx.coroutines.launch

enum class NfcHardwareStatus {
    READY,
    DISABLED,
    NO_HCE,
    NO_NFC
}

@Composable
fun CardsScreen(
    cards: List<VirtualCard>,
    activeCardId: String,
    nfcStatus: NfcHardwareStatus,
    lastTapEvent: TapFeedbackEvent?,
    recentLogs: List<ApduLogEntry>,
    onSelectCard: (String) -> Unit,
    onAddCard: (String, String, VirtualCardType) -> Unit,
    onUpdateCard: (String, String, String, VirtualCardType) -> Unit,
    onDeleteCard: (String) -> Unit,
    onSelfTestTap: () -> Unit,
    onOpenNfcSettings: () -> Unit,
    onOpenDiagLogs: () -> Unit
) {
    val activeIndex = cards.indexOfFirst { it.id == activeCardId }.coerceAtLeast(0)
    val pagerState = rememberPagerState(initialPage = activeIndex, pageCount = { cards.size })
    val scope = rememberCoroutineScope()

    var showCreateDialog by remember { mutableStateOf(false) }
    var editingCard by remember { mutableStateOf<VirtualCard?>(null) }
    var pulseActive by remember { mutableStateOf(false) }

    LaunchedEffect(activeIndex, cards.size) {
        if (cards.isNotEmpty()) {
            val target = activeIndex.coerceIn(0, cards.lastIndex)
            if (pagerState.currentPage != target && !pagerState.isScrollInProgress) {
                runCatching { pagerState.animateScrollToPage(target) }
            }
        }
    }

    LaunchedEffect(pagerState.currentPage, cards) {
        val current = cards.getOrNull(pagerState.currentPage)
        if (current != null && current.id != activeCardId) {
            onSelectCard(current.id)
        }
    }

    LaunchedEffect(lastTapEvent?.eventId) {
        if (lastTapEvent != null) {
            pulseActive = true
            delay(1400L)
            pulseActive = false
        }
    }

    val activeCard = cards.getOrNull(activeIndex) ?: cards.firstOrNull()

    Column(
        modifier = Modifier
            .fillMaxSize()
            .verticalScroll(rememberScrollState())
            .padding(vertical = 14.dp),
        verticalArrangement = Arrangement.spacedBy(12.dp)
    ) {
        // Header strip
        Row(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 16.dp),
            verticalAlignment = Alignment.CenterVertically,
            horizontalArrangement = Arrangement.SpaceBetween
        ) {
            Column {
                Text(
                    text = "虚拟门禁卡册",
                    fontSize = 18.sp,
                    fontWeight = FontWeight.SemiBold,
                    color = LabColors.InkPrimary
                )
                Text(
                    text = "左右滑动切卡 · 贴近 RC522 自动响应",
                    fontSize = 11.sp,
                    color = LabColors.InkMuted
                )
            }

            when (nfcStatus) {
                NfcHardwareStatus.READY -> StatusPill(
                    text = "HCE 就绪",
                    accent = LabColors.Emerald,
                    softBg = LabColors.EmeraldSoft
                )
                NfcHardwareStatus.DISABLED -> StatusPill(
                    text = "NFC 已关 · 开启",
                    accent = LabColors.Amber,
                    softBg = LabColors.AmberSoft,
                    onClick = onOpenNfcSettings
                )
                NfcHardwareStatus.NO_HCE -> StatusPill(
                    text = "不支持 HCE",
                    accent = LabColors.Vermilion,
                    softBg = LabColors.VermilionSoft
                )
                NfcHardwareStatus.NO_NFC -> StatusPill(
                    text = "无 NFC 硬件",
                    accent = LabColors.InkMuted,
                    softBg = LabColors.ChassisBg
                )
            }
        }

        // Virtual Aluminum Card Carousel
        if (cards.isNotEmpty()) {
            HorizontalPager(
                state = pagerState,
                contentPadding = PaddingValues(horizontal = 24.dp),
                pageSpacing = 12.dp,
                modifier = Modifier.fillMaxWidth()
            ) { page ->
                val card = cards.getOrNull(page) ?: return@HorizontalPager
                val isSelected = card.id == activeCard?.id
                AluminumAccessCard(
                    card = card,
                    isSelected = isSelected,
                    isPulsing = isSelected && pulseActive,
                    onClick = {
                        if (page in cards.indices) {
                            scope.launch { runCatching { pagerState.animateScrollToPage(page) } }
                        }
                    }
                )
            }

            // Pager dots
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.Center,
                verticalAlignment = Alignment.CenterVertically
            ) {
                cards.forEachIndexed { idx, _ ->
                    val selected = idx == pagerState.currentPage
                    Box(
                        modifier = Modifier
                            .padding(horizontal = 3.dp)
                            .height(6.dp)
                            .width(if (selected) 18.dp else 6.dp)
                            .clip(CircleShape)
                            .background(if (selected) LabColors.InkPrimary else LabColors.Hairline)
                            .clickable {
                                if (idx in cards.indices) {
                                    scope.launch { runCatching { pagerState.animateScrollToPage(idx) } }
                                }
                            }
                    )
                }
            }
        }

        // Live HCE Feedback & Quick Actions
        Column(
            modifier = Modifier
                .fillMaxWidth()
                .padding(horizontal = 16.dp),
            verticalArrangement = Arrangement.spacedBy(12.dp)
        ) {
            val statusBorder by animateColorAsState(
                targetValue = if (pulseActive) LabColors.Emerald else LabColors.Hairline,
                animationSpec = tween(250),
                label = "pulseBorder"
            )
            val statusBg by animateColorAsState(
                targetValue = if (pulseActive) LabColors.EmeraldSoft else LabColors.Surface,
                animationSpec = tween(250),
                label = "pulseBg"
            )

            Surface(
                modifier = Modifier.fillMaxWidth(),
                shape = RoundedCornerShape(12.dp),
                color = statusBg,
                border = BorderStroke(1.dp, statusBorder)
            ) {
                Row(
                    modifier = Modifier
                        .fillMaxWidth()
                        .padding(horizontal = 14.dp, vertical = 12.dp),
                    verticalAlignment = Alignment.CenterVertically,
                    horizontalArrangement = Arrangement.SpaceBetween
                ) {
                    Column(modifier = Modifier.weight(1f)) {
                        Text(
                            text = if (pulseActive && lastTapEvent != null) {
                                val tag = if (lastTapEvent.isSelfTest) "本地自检响应" else "已响应 RC522 读卡器"
                                "$tag · ${lastTapEvent.responseBytes}B OK"
                            } else {
                                "当前激活出卡：${activeCard?.name ?: "--"}"
                            },
                            fontSize = 13.sp,
                            fontWeight = FontWeight.SemiBold,
                            color = if (pulseActive) LabColors.Emerald else LabColors.InkPrimary
                        )
                        Text(
                            text = if (pulseActive && lastTapEvent != null) {
                                "已发送 UID ${lastTapEvent.cardUid} (SW 90 00)"
                            } else {
                                "前台已启用优先路由，贴近读卡器免弹系统钱包"
                            },
                            fontSize = 11.sp,
                            color = LabColors.InkSecondary
                        )
                    }
                    Box(
                        modifier = Modifier
                            .size(10.dp)
                            .clip(CircleShape)
                            .background(if (pulseActive) LabColors.Emerald else LabColors.Cobalt)
                    )
                }
            }

            // Action Buttons Row
            Row(
                modifier = Modifier.fillMaxWidth(),
                horizontalArrangement = Arrangement.spacedBy(8.dp)
            ) {
                Button(
                    onClick = { showCreateDialog = true },
                    modifier = Modifier.weight(1f),
                    shape = RoundedCornerShape(10.dp),
                    colors = ButtonDefaults.buttonColors(containerColor = LabColors.InkPrimary),
                    contentPadding = PaddingValues(vertical = 11.dp)
                ) {
                    Text("+ 新增卡", fontSize = 12.sp, fontWeight = FontWeight.SemiBold)
                }

                OutlinedButton(
                    onClick = { editingCard = activeCard },
                    enabled = activeCard != null,
                    modifier = Modifier.weight(1f),
                    shape = RoundedCornerShape(10.dp),
                    border = BorderStroke(1.dp, LabColors.Hairline),
                    contentPadding = PaddingValues(vertical = 11.dp)
                ) {
                    Text("编辑此卡", fontSize = 12.sp, color = LabColors.InkPrimary)
                }

                OutlinedButton(
                    onClick = onSelfTestTap,
                    enabled = activeCard != null,
                    modifier = Modifier.weight(1f),
                    shape = RoundedCornerShape(10.dp),
                    border = BorderStroke(1.dp, LabColors.Hairline),
                    contentPadding = PaddingValues(vertical = 11.dp)
                ) {
                    Text("模拟感应", fontSize = 12.sp, color = LabColors.Emerald)
                }
            }

            // Recent Tap Records
            LabPanel(
                title = "最近感应流水",
                subtitle = "ISO 14443-4 APDU 响应记录",
                trailing = {
                    Text(
                        text = "抓包详情 →",
                        fontSize = 11.sp,
                        fontWeight = FontWeight.Medium,
                        color = LabColors.Cobalt,
                        modifier = Modifier.clickable(onClick = onOpenDiagLogs)
                    )
                }
            ) {
                val tapEntries = recentLogs.filter { it.direction != "DEACTIVATED" }.take(5)
                if (tapEntries.isEmpty()) {
                    Text(
                        text = "暂无感应记录。将手机背面 NFC 天线贴近 RC522 模块，或点击上方「模拟感应」自检协议输出。",
                        fontSize = 12.sp,
                        color = LabColors.InkMuted
                    )
                } else {
                    tapEntries.forEachIndexed { i, entry ->
                        if (i > 0) {
                            HorizontalDivider(
                                modifier = Modifier.padding(vertical = 8.dp),
                                color = LabColors.HairlineSoft
                            )
                        }
                        Row(
                            modifier = Modifier.fillMaxWidth(),
                            verticalAlignment = Alignment.CenterVertically,
                            horizontalArrangement = Arrangement.SpaceBetween
                        ) {
                            Column(modifier = Modifier.weight(1f)) {
                                Row(verticalAlignment = Alignment.CenterVertically) {
                                    Text(
                                        text = entry.cardName ?: entry.commandName,
                                        fontSize = 12.sp,
                                        fontWeight = FontWeight.SemiBold,
                                        color = LabColors.InkPrimary
                                    )
                                    if (entry.direction == "SELF_TEST") {
                                        Spacer(modifier = Modifier.width(6.dp))
                                        Text(
                                            text = "自检",
                                            fontSize = 10.sp,
                                            color = LabColors.Cobalt
                                        )
                                    }
                                }
                                Text(
                                    text = "TX: ${entry.txHex ?: "--"}",
                                    style = MonoStyle.copy(fontSize = 11.sp),
                                    color = LabColors.InkSecondary
                                )
                            }
                            Column(horizontalAlignment = Alignment.End) {
                                Text(
                                    text = if (entry.success) "90 00 OK" else "ERR",
                                    style = MonoStyle.copy(fontSize = 11.sp, fontWeight = FontWeight.SemiBold),
                                    color = if (entry.success) LabColors.Emerald else LabColors.Vermilion
                                )
                                Text(
                                    text = entry.timeLabel,
                                    style = MonoStyle.copy(fontSize = 10.sp),
                                    color = LabColors.InkMuted
                                )
                            }
                        }
                    }
                }
            }
        }
    }

    if (showCreateDialog) {
        CardEditorDialog(
            initialCard = null,
            canDelete = false,
            onDismiss = { showCreateDialog = false },
            onSave = { name, uid, type ->
                onAddCard(name, uid, type)
                showCreateDialog = false
            }
        )
    }

    editingCard?.let { card ->
        CardEditorDialog(
            initialCard = card,
            canDelete = cards.size > 1,
            onDismiss = { editingCard = null },
            onSave = { name, uid, type ->
                onUpdateCard(card.id, name, uid, type)
                editingCard = null
            },
            onDelete = {
                onDeleteCard(card.id)
                editingCard = null
            }
        )
    }
}

@Composable
private fun AluminumAccessCard(
    card: VirtualCard,
    isSelected: Boolean,
    isPulsing: Boolean,
    onClick: () -> Unit
) {
    val accent = when (card.cardType) {
        VirtualCardType.OWNER -> LabColors.Emerald
        VirtualCardType.BACKUP -> LabColors.Cobalt
        VirtualCardType.GUEST -> LabColors.Amber
        VirtualCardType.UNREGISTERED -> LabColors.Vermilion
    }
    val softAccent = when (card.cardType) {
        VirtualCardType.OWNER -> LabColors.EmeraldSoft
        VirtualCardType.BACKUP -> LabColors.CobaltSoft
        VirtualCardType.GUEST -> LabColors.AmberSoft
        VirtualCardType.UNREGISTERED -> LabColors.VermilionSoft
    }

    val borderColor by animateColorAsState(
        targetValue = when {
            isPulsing -> LabColors.Emerald
            isSelected -> LabColors.InkPrimary
            else -> LabColors.Hairline
        },
        animationSpec = tween(220),
        label = "cardBorder"
    )

    val shape = RoundedCornerShape(18.dp)
    Box(
        modifier = Modifier
            .fillMaxWidth()
            .height(206.dp)
            .clip(shape)
            .background(
                Brush.linearGradient(
                    colors = listOf(LabColors.CardAluminumTop, LabColors.CardAluminumBottom)
                )
            )
            .border(
                width = if (isPulsing) 2.dp else 1.2.dp,
                color = borderColor,
                shape = shape
            )
            .clickable(onClick = onClick)
    ) {
        // Precision CAD dot-grid & subtle accent bar
        Canvas(modifier = Modifier.fillMaxSize()) {
            val step = 18.dp.toPx()
            val dotColor = Color(0xFFD0D4CC)
            var y = step
            while (y < size.height) {
                var x = step
                while (x < size.width) {
                    drawCircle(color = dotColor, radius = 1.1.dp.toPx(), center = Offset(x, y))
                    x += step
                }
                y += step
            }
            // Left precision accent edge
            drawRect(
                color = accent,
                topLeft = Offset(0f, 0f),
                size = Size(5.dp.toPx(), size.height)
            )
            // Subtle contactless arcs on top-right
            val cx = size.width - 34.dp.toPx()
            val cy = 34.dp.toPx()
            listOf(10.dp, 16.dp, 22.dp).forEachIndexed { idx, r ->
                val radius = r.toPx()
                drawArc(
                    color = (if (isPulsing) LabColors.Emerald else LabColors.InkMuted).copy(
                        alpha = if (isPulsing) 0.8f - idx * 0.18f else 0.45f - idx * 0.1f
                    ),
                    startAngle = -42f,
                    sweepAngle = 84f,
                    useCenter = false,
                    topLeft = Offset(cx - radius, cy - radius),
                    size = Size(radius * 2, radius * 2),
                    style = Stroke(width = 1.6.dp.toPx(), cap = StrokeCap.Round)
                )
            }
        }

        Column(
            modifier = Modifier
                .fillMaxSize()
                .padding(start = 22.dp, end = 18.dp, top = 16.dp, bottom = 16.dp),
            verticalArrangement = Arrangement.SpaceBetween
        ) {
            // Top row: brand + tag
            Row(
                modifier = Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.SpaceBetween
            ) {
                Column {
                    Text(
                        text = "HOMEGUARD · ACCESS PASS",
                        style = MonoStyle.copy(fontSize = 10.sp, letterSpacing = 0.8.sp),
                        color = LabColors.InkMuted
                    )
                    Spacer(modifier = Modifier.height(2.dp))
                    Text(
                        text = card.name,
                        fontSize = 18.sp,
                        fontWeight = FontWeight.SemiBold,
                        color = LabColors.InkPrimary
                    )
                }

                StatusPill(
                    text = card.cardType.tagEn,
                    accent = accent,
                    softBg = softAccent
                )
            }

            // Middle row: EMV Chip + 4-byte UID
            Row(
                modifier = Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.spacedBy(14.dp)
            ) {
                EmvChipGraphic()
                Column {
                    Text(
                        text = "VIRTUAL UID (4B)",
                        style = MonoStyle.copy(fontSize = 9.sp, letterSpacing = 0.7.sp),
                        color = LabColors.InkMuted
                    )
                    Text(
                        text = card.formattedUid,
                        style = MonoStyle.copy(
                            fontSize = 23.sp,
                            fontWeight = FontWeight.Bold,
                            letterSpacing = 1.4.sp
                        ),
                        color = LabColors.InkPrimary
                    )
                }
            }

            // Bottom row: AID & protocol info
            Row(
                modifier = Modifier.fillMaxWidth(),
                verticalAlignment = Alignment.CenterVertically,
                horizontalArrangement = Arrangement.SpaceBetween
            ) {
                Text(
                    text = "AID ${ApduProtocol.AID_HEX}",
                    style = MonoStyle.copy(fontSize = 10.sp),
                    color = LabColors.InkSecondary
                )
                Text(
                    text = "ISO14443-4 · ${card.cardType.label}",
                    fontSize = 10.sp,
                    fontWeight = FontWeight.Medium,
                    color = LabColors.InkSecondary
                )
            }
        }
    }
}

@Composable
private fun EmvChipGraphic() {
    Canvas(modifier = Modifier.size(width = 40.dp, height = 30.dp)) {
        val w = size.width
        val h = size.height
        val cr = 5.dp.toPx()
        drawRoundRect(
            brush = Brush.linearGradient(
                listOf(LabColors.ChipGold, Color(0xFFDFCFA3), LabColors.ChipGold)
            ),
            cornerRadius = CornerRadius(cr, cr)
        )
        drawRoundRect(
            color = LabColors.ChipGoldDark,
            cornerRadius = CornerRadius(cr, cr),
            style = Stroke(width = 1.dp.toPx())
        )
        val lineColor = LabColors.ChipGoldDark.copy(alpha = 0.7f)
        val strokeW = 0.9.dp.toPx()
        drawLine(lineColor, Offset(w * 0.34f, 0f), Offset(w * 0.34f, h), strokeW)
        drawLine(lineColor, Offset(w * 0.66f, 0f), Offset(w * 0.66f, h), strokeW)
        drawLine(lineColor, Offset(0f, h * 0.35f), Offset(w * 0.34f, h * 0.35f), strokeW)
        drawLine(lineColor, Offset(0f, h * 0.65f), Offset(w * 0.34f, h * 0.65f), strokeW)
        drawLine(lineColor, Offset(w * 0.66f, h * 0.35f), Offset(w, h * 0.35f), strokeW)
        drawLine(lineColor, Offset(w * 0.66f, h * 0.65f), Offset(w, h * 0.65f), strokeW)
    }
}
