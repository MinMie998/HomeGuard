# Keep Android entrypoints & HCE service intact under R8
-keep class com.homeguard.app.HomeGuardApplication { *; }
-keep class com.homeguard.app.MainActivity { *; }
-keep class com.homeguard.app.nfc.HomeGuardHceService { *; }
-keep class com.homeguard.app.nfc.NfcKeepAliveService { *; }

# Keep enum values/valueOf used by DataSourceMode & VirtualCardType
-keepclassmembers enum com.homeguard.app.** {
    public static **[] values();
    public static ** valueOf(java.lang.String);
}
