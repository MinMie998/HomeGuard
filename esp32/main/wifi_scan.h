#ifndef HG_WIFI_SCAN_H
#define HG_WIFI_SCAN_H

#include <stdint.h>
#include "wifi_credentials.h"

#define HG_WIFI_SCAN_LIMIT 6

typedef enum {
    HG_SCAN_IDLE,
    HG_SCAN_RUNNING,
    HG_SCAN_READY,
    HG_SCAN_FAILED
} HgWifiScanPhase;

typedef struct {
    char ssid[33];
    int8_t rssi_dbm;
} HgScannedNetwork;

typedef struct {
    HgWifiScanPhase phase;
    size_t count;
    HgScannedNetwork networks[HG_WIFI_SCAN_LIMIT];
} HgWifiScan;

void hg_wifi_scan_add(HgWifiScan *scan, const char *ssid, int8_t rssi_dbm);
size_t hg_wifi_scan_json(char *out, size_t capacity, const HgWifiScan *scan);

#endif
