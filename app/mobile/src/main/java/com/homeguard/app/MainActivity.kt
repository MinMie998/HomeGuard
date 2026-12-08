package com.homeguard.app

import android.Manifest
import android.content.ComponentName
import android.content.Context
import android.content.Intent
import android.content.pm.PackageManager
import android.net.Uri
import android.nfc.NfcAdapter
import android.nfc.cardemulation.CardEmulation
import android.os.Build
import android.os.Bundle
import android.os.PowerManager
import android.os.VibrationEffect
import android.os.Vibrator
import android.os.VibratorManager
import android.provider.Settings
import androidx.activity.ComponentActivity
import androidx.activity.compose.setContent
import androidx.activity.result.contract.ActivityResultContracts
import androidx.core.content.ContextCompat
import androidx.compose.foundation.background
import androidx.compose.foundation.border
import androidx.compose.foundation.clickable
import androidx.compose.foundation.layout.Arrangement
import androidx.compose.foundation.layout.Box
import androidx.compose.foundation.layout.Column
import androidx.compose.foundation.layout.Row
import androidx.compose.foundation.layout.Spacer
import androidx.compose.foundation.layout.fillMaxSize
import androidx.compose.foundation.layout.fillMaxWidth
import androidx.compose.foundation.layout.height
import androidx.compose.foundation.layout.navigationBarsPadding
import androidx.compose.foundation.layout.padding
import androidx.compose.foundation.layout.statusBarsPadding
import androidx.compose.foundation.shape.RoundedCornerShape
import androidx.compose.material3.HorizontalDivider
import androidx.compose.material3.Scaffold
import androidx.compose.material3.Text
import androidx.compose.runtime.Composable
import androidx.compose.runtime.LaunchedEffect
import androidx.compose.runtime.collectAsState
import androidx.compose.runtime.getValue
import androidx.compose.runtime.mutableIntStateOf
import androidx.compose.runtime.mutableStateOf
import androidx.compose.runtime.setValue
import androidx.compose.ui.Alignment
import androidx.compose.ui.Modifier
import androidx.compose.ui.draw.clip
import androidx.compose.ui.graphics.Color
import androidx.compose.ui.text.font.FontWeight
import androidx.compose.ui.unit.dp
import androidx.compose.ui.unit.sp
import com.homeguard.app.network.GatewayClient
import com.homeguard.app.nfc.ApduProtocol
import com.homeguard.app.nfc.HomeGuardHceService
import com.homeguard.app.nfc.NfcKeepAliveService
import com.homeguard.app.ui.components.TabIconCanvas
import com.homeguard.app.ui.screens.CardsScreen
import com.homeguard.app.ui.screens.DiagScreen
import com.homeguard.app.ui.screens.MonitorScreen
import com.homeguard.app.ui.screens.NfcHardwareStatus
import com.homeguard.app.ui.theme.HomeGuardTheme
import com.homeguard.app.ui.theme.LabColors
import com.homeguard.app.ui.theme.MonoStyle

class MainActivity : ComponentActivity() {
    private val app by lazy { application as HomeGuardApplication }
    private var nfcAdapter: NfcAdapter? = null
    private var cardEmulation: CardEmulation? = null
    private val hceComponent by lazy { ComponentName(this, HomeGuardHceService::class.java) }

    private var selectedTab by mutableIntStateOf(0)
    private var isResumed by mutableStateOf(false)
    private var nfcStatus by mutableStateOf(NfcHardwareStatus.NO_NFC)
    private var isBatteryIgnored by mutableStateOf(true)
    private var hideBatteryBanner by mutableStateOf(false)
    private var deepLinkNotice by mutableStateOf<String?>(null)
    private var lastCrashLog by mutableStateOf<String?>(null)
    private var systemExitReport by mutableStateOf<String?>(null)

    private val notificationPermissionLauncher = registerForActivityResult(
        ActivityResultContracts.RequestPermission()
    ) { _ ->
        if (app.gatewaySettings.settings.value.keepAliveEnabled) {
            NfcKeepAliveService.start(this)
        }
    }

    override fun onCreate(savedInstanceState: Bundle?) {
        super.onCreate(savedInstanceState)
        nfcAdapter = runCatching { NfcAdapter.getDefaultAdapter(this) }.getOrNull()
        cardEmulation = nfcAdapter?.let { runCatching { CardEmulation.getInstance(it) }.getOrNull() }
        lastCrashLog = runCatching { CrashRecorder.getLastCrash(this) }.getOrNull()
        systemExitReport = runCatching { CrashRecorder.getSystemExitDiagnostics(this) }.getOrNull()
        runCatching { handleIncomingIntent(intent) }
        refreshNfcStatus()
        refreshBatteryStatus()

        setContent {
            HomeGuardTheme {
                HomeGuardRoot()
            }
        }
    }

    override fun onNewIntent(intent: Intent) {
        super.onNewIntent(intent)
        setIntent(intent)
        runCatching { handleIncomingIntent(intent) }
    }

    override fun onResume() {
        super.onResume()
        isResumed = true
        refreshNfcStatus()
        refreshBatteryStatus()
        if (app.gatewaySettings.settings.value.keepAliveEnabled) {
            NfcKeepAliveService.start(this)
        }
        if (selectedTab != 0) {
            app.gatewayPoller.start()
        }
        if (nfcStatus == NfcHardwareStatus.READY) {
            runCatching { cardEmulation?.setPreferredService(this, hceComponent) }
        }
    }

    override fun onPause() {
        super.onPause()
        isResumed = false
        runCatching { cardEmulation?.unsetPreferredService(this) }
        app.gatewayPoller.stop()
    }

    private fun refreshNfcStatus() {
        val adapter = nfcAdapter
        val hasHce = runCatching {
            packageManager.hasSystemFeature(PackageManager.FEATURE_NFC_HOST_CARD_EMULATION)
        }.getOrDefault(false)
        val enabled = runCatching { adapter?.isEnabled == true }.getOrDefault(false)
        nfcStatus = when {
            adapter == null -> NfcHardwareStatus.NO_NFC
            !hasHce -> NfcHardwareStatus.NO_HCE
            !enabled -> NfcHardwareStatus.DISABLED
            else -> NfcHardwareStatus.READY
        }
    }

    private fun handleIncomingIntent(intent: Intent?) {
        val data: Uri = intent?.data ?: return
        if (data.scheme == "homeguard" && data.host == "connect") {
            val ip = data.getQueryParameter("ip")?.trim().orEmpty()
            if (ip.isNotEmpty()) {
                app.gatewaySettings.setLanHost(ip, switchToLan = true)
                selectedTab = 1
                deepLinkNotice = "已通过配网页自动填入网关：$ip"
            }
        }
    }

    private fun triggerHapticTick() {
        runCatching {
            val vibrator = if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.S) {
                val mgr = getSystemService(Context.VIBRATOR_MANAGER_SERVICE) as? VibratorManager
                mgr?.defaultVibrator
            } else {
                @Suppress("DEPRECATION")
                getSystemService(Context.VIBRATOR_SERVICE) as? Vibrator
            }
            vibrator?.vibrate(VibrationEffect.createOneShot(45L, VibrationEffect.DEFAULT_AMPLITUDE))
        }
    }

    private fun openNfcSettings() {
        runCatching {
            startActivity(Intent(Settings.ACTION_NFC_SETTINGS))
        }
    }

    private fun openSetupPortal() {
        val uri = Uri.parse(GatewayClient.buildSetupUrl())
        runCatching {
            startActivity(Intent(Intent.ACTION_VIEW, uri))
        }
    }

    private fun refreshBatteryStatus() {
        isBatteryIgnored = runCatching {
            val pm = getSystemService(Context.POWER_SERVICE) as? PowerManager
            pm?.isIgnoringBatteryOptimizations(packageName) ?: true
        }.getOrDefault(true)
    }

    private fun requestIgnoreBatteryOptimizations() {
        val launched = runCatching {
            val intent = Intent(
                Settings.ACTION_REQUEST_IGNORE_BATTERY_OPTIMIZATIONS,
                Uri.parse("package:$packageName")
            )
            startActivity(intent)
            true
        }.getOrDefault(false)
        if (!launched) {
            openAppSystemSettings()
        }
    }

    private fun openAppSystemSettings() {
        runCatching {
            val intent = Intent(
                Settings.ACTION_APPLICATION_DETAILS_SETTINGS,
                Uri.parse("package:$packageName")
            )
            startActivity(intent)
        }
    }

    private fun toggleKeepAlive(enabled: Boolean) {
        app.gatewaySettings.setKeepAliveEnabled(enabled)
        if (enabled) {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.TIRAMISU &&
                ContextCompat.checkSelfPermission(this, Manifest.permission.POST_NOTIFICATIONS) != PackageManager.PERMISSION_GRANTED
            ) {
                runCatching {
                    notificationPermissionLauncher.launch(Manifest.permission.POST_NOTIFICATIONS)
                }
            } else {
                NfcKeepAliveService.start(this)
            }
        } else {
            NfcKeepAliveService.stop(this)
        }
    }

    @Composable
    private fun HomeGuardRoot() {
        val cards by app.cardRepository.cards.collectAsState()
        val activeCardId by app.cardRepository.activeCardId.collectAsState()
        val apduLogs by app.apduLogBus.entries.collectAsState()
        val lastTapEvent by app.apduLogBus.lastTapEvent.collectAsState()
        val settings by app.gatewaySettings.settings.collectAsState()

        LaunchedEffect(selectedTab, isResumed) {
            if (isResumed && selectedTab != 0) {
                app.gatewayPoller.start()
            } else {
                app.gatewayPoller.stop()
            }
        }

        LaunchedEffect(lastTapEvent?.eventId) {
            if (lastTapEvent != null) {
                triggerHapticTick()
            }
        }

        Scaffold(
            modifier = Modifier
                .fillMaxSize()
                .background(LabColors.DraftingBg),
            containerColor = LabColors.DraftingBg,
            topBar = {
                Column(
                    modifier = Modifier
                        .fillMaxWidth()
                        .background(LabColors.SurfaceAlt)
                        .statusBarsPadding()
                ) {
                    Row(
                        modifier = Modifier
                            .fillMaxWidth()
                            .height(50.dp)
                            .padding(horizontal = 16.dp),
                        verticalAlignment = Alignment.CenterVertically,
                        horizontalArrangement = Arrangement.SpaceBetween
                    ) {
                        Row(verticalAlignment = Alignment.CenterVertically) {
                            Box(
                                modifier = Modifier
                                    .clip(RoundedCornerShape(6.dp))
                                    .background(LabColors.InkPrimary)
                                    .padding(horizontal = 7.dp, vertical = 3.dp)
                            ) {
                                Text(
                                    text = "HG",
                                    style = MonoStyle.copy(fontSize = 11.sp, fontWeight = FontWeight.Bold),
                                    color = Color.White
                                )
                            }
                            Spacer(modifier = Modifier.padding(horizontal = 4.dp))
                            Text(
                                text = "HomeGuard Mobile",
                                fontSize = 15.sp,
                                fontWeight = FontWeight.SemiBold,
                                color = LabColors.InkPrimary
                            )
                        }
                        Text(
                            text = "v${BuildConfig.VERSION_NAME}",
                            style = MonoStyle.copy(fontSize = 11.sp),
                            color = LabColors.InkMuted
                        )
                    }
                    deepLinkNotice?.let { notice ->
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .background(LabColors.EmeraldSoft)
                                .padding(horizontal = 16.dp, vertical = 6.dp),
                            horizontalArrangement = Arrangement.SpaceBetween,
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Text(text = notice, fontSize = 11.sp, color = LabColors.Emerald)
                            Text(
                                text = "知道了",
                                fontSize = 11.sp,
                                fontWeight = FontWeight.SemiBold,
                                color = LabColors.Emerald,
                                modifier = Modifier.clickable { deepLinkNotice = null }
                            )
                        }
                    }
                    if (!isBatteryIgnored && !hideBatteryBanner) {
                        Row(
                            modifier = Modifier
                                .fillMaxWidth()
                                .background(LabColors.AmberSoft)
                                .padding(horizontal = 16.dp, vertical = 6.dp),
                            horizontalArrangement = Arrangement.SpaceBetween,
                            verticalAlignment = Alignment.CenterVertically
                        ) {
                            Text(
                                text = "未加入电池白名单，可能被系统后台清理",
                                fontSize = 11.sp,
                                color = LabColors.Amber,
                                modifier = Modifier.weight(1f)
                            )
                            Spacer(modifier = Modifier.padding(horizontal = 4.dp))
                            Text(
                                text = "一键放行",
                                fontSize = 11.sp,
                                fontWeight = FontWeight.SemiBold,
                                color = LabColors.InkPrimary,
                                modifier = Modifier.clickable { requestIgnoreBatteryOptimizations() }
                            )
                            Spacer(modifier = Modifier.padding(horizontal = 6.dp))
                            Text(
                                text = "×",
                                fontSize = 13.sp,
                                fontWeight = FontWeight.Bold,
                                color = LabColors.Amber,
                                modifier = Modifier.clickable { hideBatteryBanner = true }
                            )
                        }
                    }
                    HorizontalDivider(color = LabColors.Hairline)
                }
            },
            bottomBar = {
                Column(
                    modifier = Modifier
                        .fillMaxWidth()
                        .background(LabColors.Surface)
                        .navigationBarsPadding()
                ) {
                    HorizontalDivider(color = LabColors.Hairline)
                    Row(
                        modifier = Modifier
                            .fillMaxWidth()
                            .padding(horizontal = 12.dp, vertical = 8.dp),
                        horizontalArrangement = Arrangement.spacedBy(8.dp)
                    ) {
                        BottomTabItem(
                            label = "门卡",
                            iconKind = "nfc",
                            selected = selectedTab == 0,
                            onClick = { selectedTab = 0 },
                            modifier = Modifier.weight(1f)
                        )
                        BottomTabItem(
                            label = "监控",
                            iconKind = "monitor",
                            selected = selectedTab == 1,
                            onClick = { selectedTab = 1 },
                            modifier = Modifier.weight(1f)
                        )
                        BottomTabItem(
                            label = "联调",
                            iconKind = "diag",
                            selected = selectedTab == 2,
                            onClick = { selectedTab = 2 },
                            modifier = Modifier.weight(1f)
                        )
                    }
                }
            }
        ) { innerPadding ->
            Box(
                modifier = Modifier
                    .fillMaxSize()
                    .padding(innerPadding)
            ) {
                when (selectedTab) {
                    0 -> CardsScreen(
                        cards = cards,
                        activeCardId = activeCardId,
                        nfcStatus = nfcStatus,
                        lastTapEvent = lastTapEvent,
                        recentLogs = apduLogs,
                        onSelectCard = { app.cardRepository.selectCard(it) },
                        onAddCard = { name, uid, type -> app.cardRepository.addCard(name, uid, type) },
                        onUpdateCard = { id, name, uid, type ->
                            app.cardRepository.updateCard(id, name, uid, type)
                        },
                        onDeleteCard = { app.cardRepository.deleteCard(it) },
                        onSelfTestTap = {
                            val active = app.cardRepository.getActiveCardSnapshot()
                            val rx = ApduProtocol.buildSelectAidCommand(includeLe = true)
                            val res = ApduProtocol.handleCommand(rx, active)
                            app.apduLogBus.recordExchange(
                                commandName = res.commandName,
                                card = active,
                                rx = rx,
                                tx = res.response,
                                matchedCard = res.matchedCard,
                                isSelfTest = true
                            )
                        },
                        onOpenNfcSettings = ::openNfcSettings,
                        onOpenDiagLogs = { selectedTab = 2 }
                    )
                    1 -> MonitorScreen(
                        settings = settings,
                        monitorFlow = app.gatewayPoller.state,
                        discoveryController = app.gatewayDiscovery,
                        onSelectMode = { app.gatewaySettings.setMode(it) }
                    )
                    else -> DiagScreen(
                        settings = settings,
                        monitorFlow = app.gatewayPoller.state,
                        discoveryController = app.gatewayDiscovery,
                        apduLogs = apduLogs,
                        updateController = app.updateController,
                        lastCrashLog = lastCrashLog,
                        systemExitReport = systemExitReport,
                        isBatteryIgnored = isBatteryIgnored,
                        onRequestBatteryWhitelist = ::requestIgnoreBatteryOptimizations,
                        onOpenAppSettings = ::openAppSystemSettings,
                        onToggleKeepAlive = ::toggleKeepAlive,
                        onClearCrashLog = {
                            CrashRecorder.clear(this@MainActivity)
                            lastCrashLog = null
                        },
                        onApplyLanHost = { host -> app.gatewaySettings.setLanHost(host, switchToLan = true) },
                        onSaveUpdateConfig = { repo, mirror ->
                            app.gatewaySettings.setUpdateConfig(repo, mirror)
                        },
                        onSelectUpdateRoute = { routeId ->
                            app.gatewaySettings.setUpdateRouteId(routeId)
                        },
                        onOpenExternalUrl = { url ->
                            runCatching {
                                startActivity(Intent(Intent.ACTION_VIEW, Uri.parse(url)))
                            }
                        },
                        onOpenSetupPortal = ::openSetupPortal,
                        onClearLogs = { app.apduLogBus.clear() },
                        onExportLogs = { app.apduLogBus.exportText() }
                    )
                }
            }
        }
    }
}

@Composable
private fun BottomTabItem(
    label: String,
    iconKind: String,
    selected: Boolean,
    onClick: () -> Unit,
    modifier: Modifier = Modifier
) {
    val shape = RoundedCornerShape(10.dp)
    Column(
        modifier = modifier
            .clip(shape)
            .background(if (selected) LabColors.DraftingBg else Color.Transparent)
            .then(
                if (selected) Modifier.border(1.dp, LabColors.Hairline, shape) else Modifier
            )
            .clickable(onClick = onClick)
            .padding(vertical = 7.dp),
        horizontalAlignment = Alignment.CenterHorizontally,
        verticalArrangement = Arrangement.spacedBy(3.dp)
    ) {
        TabIconCanvas(
            kind = iconKind,
            tint = if (selected) LabColors.InkPrimary else LabColors.InkMuted
        )
        Text(
            text = label,
            fontSize = 11.sp,
            fontWeight = if (selected) FontWeight.SemiBold else FontWeight.Medium,
            color = if (selected) LabColors.InkPrimary else LabColors.InkMuted
        )
    }
}
