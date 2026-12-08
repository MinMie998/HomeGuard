package com.homeguard.app.nfc

import android.app.Notification
import android.app.NotificationChannel
import android.app.NotificationManager
import android.app.PendingIntent
import android.app.Service
import android.content.Context
import android.content.Intent
import android.content.pm.ServiceInfo
import android.os.Build
import android.os.IBinder
import androidx.core.app.NotificationCompat
import androidx.core.content.ContextCompat
import com.homeguard.app.HomeGuardApplication
import com.homeguard.app.MainActivity
import com.homeguard.app.R
import kotlinx.coroutines.CoroutineScope
import kotlinx.coroutines.Dispatchers
import kotlinx.coroutines.Job
import kotlinx.coroutines.SupervisorJob
import kotlinx.coroutines.cancel
import kotlinx.coroutines.flow.combine
import kotlinx.coroutines.launch

class NfcKeepAliveService : Service() {
    private val serviceScope = CoroutineScope(SupervisorJob() + Dispatchers.Main.immediate)
    private var syncJob: Job? = null

    override fun onBind(intent: Intent?): IBinder? = null

    override fun onStartCommand(intent: Intent?, flags: Int, startId: Int): Int {
        ensureNotificationChannel()
        val notification = buildNotification()
        runCatching {
            if (Build.VERSION.SDK_INT >= Build.VERSION_CODES.UPSIDE_DOWN_CAKE) {
                startForeground(
                    NOTIFICATION_ID,
                    notification,
                    ServiceInfo.FOREGROUND_SERVICE_TYPE_SPECIAL_USE
                )
            } else {
                startForeground(NOTIFICATION_ID, notification)
            }
        }
        startCardObserver()
        return START_STICKY
    }

    override fun onDestroy() {
        syncJob?.cancel()
        serviceScope.cancel()
        runCatching { stopForeground(STOP_FOREGROUND_REMOVE) }
        super.onDestroy()
    }

    private fun startCardObserver() {
        if (syncJob?.isActive == true) return
        val app = application as? HomeGuardApplication ?: return
        syncJob = serviceScope.launch {
            app.cardRepository.cards
                .combine(app.cardRepository.activeCardId) { _, _ ->
                    app.cardRepository.getActiveCardSnapshot()
                }
                .collect { card ->
                    val mgr = getSystemService(NotificationManager::class.java)
                    runCatching { mgr?.notify(NOTIFICATION_ID, buildNotification(card)) }
                }
        }
    }

    private fun ensureNotificationChannel() {
        val mgr = getSystemService(NotificationManager::class.java) ?: return
        val channel = NotificationChannel(
            CHANNEL_ID,
            "NFC 门禁常驻保活",
            NotificationManager.IMPORTANCE_LOW
        ).apply {
            description = "保持 HomeGuard 虚拟门禁卡后台就绪，防止系统清理管家强杀"
            setShowBadge(false)
        }
        mgr.createNotificationChannel(channel)
    }

    private fun buildNotification(explicitCard: VirtualCard? = null): Notification {
        val app = application as? HomeGuardApplication
        val activeCard = explicitCard ?: app?.cardRepository?.getActiveCardSnapshot()
        val contentText = if (activeCard != null) {
            "当前出卡：${activeCard.name} (${activeCard.formattedUid})"
        } else {
            "NFC HCE 虚拟门禁卡后台就绪"
        }

        val openIntent = Intent(this, MainActivity::class.java).apply {
            flags = Intent.FLAG_ACTIVITY_SINGLE_TOP or Intent.FLAG_ACTIVITY_CLEAR_TOP
        }
        val pi = PendingIntent.getActivity(
            this,
            0,
            openIntent,
            PendingIntent.FLAG_UPDATE_CURRENT or PendingIntent.FLAG_IMMUTABLE
        )

        return NotificationCompat.Builder(this, CHANNEL_ID)
            .setSmallIcon(R.drawable.ic_launcher_foreground)
            .setContentTitle("HomeGuard 门禁卡已就绪")
            .setContentText(contentText)
            .setOngoing(true)
            .setSilent(true)
            .setPriority(NotificationCompat.PRIORITY_LOW)
            .setCategory(NotificationCompat.CATEGORY_SERVICE)
            .setContentIntent(pi)
            .build()
    }

    companion object {
        private const val CHANNEL_ID = "homeguard_nfc_keepalive"
        private const val NOTIFICATION_ID = 1042

        fun start(context: Context) {
            runCatching {
                val intent = Intent(context.applicationContext, NfcKeepAliveService::class.java)
                ContextCompat.startForegroundService(context.applicationContext, intent)
            }
        }

        fun stop(context: Context) {
            runCatching {
                context.applicationContext.stopService(
                    Intent(context.applicationContext, NfcKeepAliveService::class.java)
                )
            }
        }
    }
}
