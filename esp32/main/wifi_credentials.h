#ifndef HG_WIFI_CREDENTIALS_H
#define HG_WIFI_CREDENTIALS_H

#include <stdbool.h>
#include <stddef.h>

typedef struct {
    char ssid[33];
    char password[64];
} HgWifiCredentials;

bool hg_wifi_ssid_valid(const char *ssid);
bool hg_wifi_credentials_valid(const HgWifiCredentials *credentials);
bool hg_wifi_decode_form(const char *body, size_t length, HgWifiCredentials *out);

#endif
