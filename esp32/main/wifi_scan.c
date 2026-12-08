#include "wifi_scan.h"

#include <stdio.h>
#include <string.h>

void hg_wifi_scan_add(HgWifiScan *scan, const char *ssid, int8_t rssi_dbm)
{
    if (!hg_wifi_ssid_valid(ssid)) {
        return;
    }
    size_t i = 0;
    for (; i < scan->count; ++i) {
        if (strcmp(scan->networks[i].ssid, ssid) == 0) {
            if (scan->networks[i].rssi_dbm >= rssi_dbm) {
                return;
            }
            memmove(&scan->networks[i], &scan->networks[i + 1],
                    (scan->count - i - 1) * sizeof(scan->networks[0]));
            --scan->count;
            break;
        }
    }

    i = 0;
    while (i < scan->count && scan->networks[i].rssi_dbm >= rssi_dbm) {
        ++i;
    }
    if (i == HG_WIFI_SCAN_LIMIT) {
        return;
    }
    if (scan->count < HG_WIFI_SCAN_LIMIT) {
        ++scan->count;
    }
    memmove(&scan->networks[i + 1], &scan->networks[i],
            (scan->count - i - 1) * sizeof(scan->networks[0]));
    memcpy(scan->networks[i].ssid, ssid, strlen(ssid) + 1);
    scan->networks[i].rssi_dbm = rssi_dbm;
}

size_t hg_wifi_scan_json(char *out, size_t capacity, const HgWifiScan *scan)
{
    static const char *const phase[] = {"idle", "scanning", "ready", "failed"};
    int count = snprintf(out, capacity, "{\"phase\":\"%s\",\"networks\":[", phase[scan->phase]);
    if (count < 0 || (size_t)count >= capacity) {
        return 0;
    }
    size_t size = (size_t)count;
    for (size_t i = 0; i < scan->count; ++i) {
        /* 合法 SSID 最长 32 字节，JSON 需要对双引号和反斜杠转义。 */
        char escaped[65];
        size_t used = 0;
        for (const char *p = scan->networks[i].ssid; *p != '\0'; ++p) {
            if (*p == '"' || *p == '\\') {
                escaped[used++] = '\\';
            }
            escaped[used++] = *p;
        }
        escaped[used] = '\0';
        count = snprintf(out + size, capacity - size, "%s{\"ssid\":\"%s\",\"rssiDbm\":%d}",
                         i ? "," : "", escaped, scan->networks[i].rssi_dbm);
        if (count < 0 || (size_t)count >= capacity - size) {
            return 0;
        }
        size += (size_t)count;
    }
    if (capacity - size < sizeof("]}")) {
        return 0;
    }
    memcpy(out + size, "]}", sizeof("]}"));
    return size + 2;
}
