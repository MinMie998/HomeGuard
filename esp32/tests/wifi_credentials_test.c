#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <string.h>

#include "wifi_scan.h"

static bool parse(const char *data, HgWifiCredentials *out)
{
    return hg_wifi_decode_form(data, strlen(data), out);
}

static void test_scan(void)
{
    HgWifiScan scan = {.phase = HG_SCAN_READY};
    hg_wifi_scan_add(&scan, "A", -80);
    hg_wifi_scan_add(&scan, "B", -40);
    hg_wifi_scan_add(&scan, "A", -35);
    hg_wifi_scan_add(&scan, "A", -60);
    hg_wifi_scan_add(&scan, "quoted\"\\", -55);
    hg_wifi_scan_add(&scan, "\xFF", -1);
    hg_wifi_scan_add(&scan, "\xED\xA0\x80", -2);
    assert(scan.count == 3 && strcmp(scan.networks[0].ssid, "A") == 0);
    assert(scan.networks[0].rssi_dbm == -35 && scan.networks[2].rssi_dbm == -55);

    hg_wifi_scan_add(&scan, "D", -60);
    hg_wifi_scan_add(&scan, "E", -70);
    hg_wifi_scan_add(&scan, "F", -100);
    hg_wifi_scan_add(&scan, "G", -85);
    assert(scan.count == HG_WIFI_SCAN_LIMIT);
    assert(strcmp(scan.networks[HG_WIFI_SCAN_LIMIT - 1].ssid, "G") == 0);

    char json[768];
    assert(hg_wifi_scan_json(json, sizeof(json), &scan));
    assert(strstr(json, "\"ssid\":\"quoted\\\"\\\\\"") != NULL);
    assert(!hg_wifi_scan_json(json, 16, &scan));
}

int main(void)
{
    HgWifiCredentials result;
    assert(parse("ssid=Home+%26+Lab&password=abc%2Bdef%3D1", &result));
    assert(strcmp(result.ssid, "Home & Lab") == 0);
    assert(strcmp(result.password, "abc+def=1") == 0);
    assert(parse("ssid=%E5%AE%B6%E9%87%8C&password=abc12345", &result));
    assert(strcmp(result.ssid, "\xE5\xAE\xB6\xE9\x87\x8C") == 0);
    assert(parse("ssid=01234567890123456789012345678901&password=12345678", &result));

    assert(!parse("ssid=&password=abc12345", &result));
    assert(!parse("ssid=A&password=abcdefg", &result));
    assert(!parse("ssid=012345678901234567890123456789012&password=12345678", &result));
    assert(!parse("ssid=A%00&password=abc12345", &result));
    assert(!parse("ssid=A%2&password=abc12345", &result));
    assert(!parse("ssid=A%GG&password=abc12345", &result));
    assert(!parse("ssid=A&password=abc%0A12345", &result));
    assert(!parse("ssid=A&password=abc12345&ssid=Extra", &result));
    assert(!parse("ssid=A&other=abc12345", &result));

    memset(&result, 'X', sizeof(result));
    assert(!hg_wifi_credentials_valid(&result));
    test_scan();
    return 0;
}
