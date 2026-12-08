#ifndef HG_WIFI_SETUP_H
#define HG_WIFI_SETUP_H

#include "esp_err.h"
#include "esp_netif.h"

#include "state_json.h"
#include "wifi_scan.h"

typedef enum {
    HG_WIFI_WAITING,
    HG_WIFI_CONNECTING,
    HG_WIFI_CONNECTED,
    HG_WIFI_FAILED
} HgWifiPhase;

typedef struct {
    bool portal_open;
    HgWifiPhase phase;
    const char *error;
    esp_ip4_addr_t station_ip;
} HgWifiStatus;

void hg_wifi_start(void);
void hg_wifi_get_status(HgWifiStatus *out);
void hg_wifi_get_scan(HgWifiScan *out);
bool hg_wifi_request_scan(void);
bool hg_wifi_submit(const HgWifiCredentials *credentials);
bool hg_wifi_is_portal_ip(esp_ip4_addr_t local_ip);
void hg_wifi_get_network(bool direct, HgNetwork *out);

#endif
