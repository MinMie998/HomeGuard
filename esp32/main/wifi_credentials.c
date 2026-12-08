#include "wifi_credentials.h"

#include <string.h>

bool hg_wifi_ssid_valid(const char *ssid)
{
    const unsigned char *p = (const unsigned char *)ssid;
    size_t length = 0;
    while (*p) {
        const unsigned lead = *p++;
        if (++length > 32 || lead < 32 || lead == 127) {
            return false;
        }
        if (lead < 128) {
            continue;
        }
        /* 浏览器使用 UTF-8，跳过无法按原名称输入的非 UTF-8 SSID。 */
        unsigned more;
        unsigned value;
        unsigned minimum;
        if (lead >= 0xC2 && lead <= 0xDF) {
            more = 1;
            value = lead & 31U;
            minimum = 0x80;
        } else if (lead >= 0xE0 && lead <= 0xEF) {
            more = 2;
            value = lead & 15U;
            minimum = 0x800;
        } else if (lead >= 0xF0 && lead <= 0xF4) {
            more = 3;
            value = lead & 7U;
            minimum = 0x10000;
        } else {
            return false;
        }
        while (more--) {
            if (++length > 32 || (*p & 0xC0U) != 0x80U) {
                return false;
            }
            value = (value << 6) | (*p++ & 63U);
        }
        if (value < minimum || value > 0x10FFFF || (value >= 0xD800 && value <= 0xDFFF)) {
            return false;
        }
    }
    return length != 0;
}

bool hg_wifi_credentials_valid(const HgWifiCredentials *credentials)
{
    const char *password_end = memchr(credentials->password, '\0', sizeof(credentials->password));
    if (!memchr(credentials->ssid, '\0', sizeof(credentials->ssid)) ||
        !hg_wifi_ssid_valid(credentials->ssid) ||
        !password_end || password_end - credentials->password < 8) {
        return false;
    }
    for (const char *p = credentials->password; p < password_end; ++p) {
        const unsigned char byte = (unsigned char)*p;
        if (byte < 32 || byte > 126) {
            return false;
        }
    }
    return true;
}

static int hex_value(char ch)
{
    if (ch >= '0' && ch <= '9') {
        return ch - '0';
    }
    if (ch >= 'A' && ch <= 'F') {
        return ch - 'A' + 10;
    }
    if (ch >= 'a' && ch <= 'f') {
        return ch - 'a' + 10;
    }
    return -1;
}

static bool decode_value(const char *input, const char *end, char *out, size_t capacity)
{
    size_t size = 0;
    while (input < end) {
        char value = *input++;
        if (value == '+') {
            value = ' ';
        } else if (value == '%') {
            if (end - input < 2) {
                return false;
            }
            const int high = hex_value(input[0]);
            const int low = hex_value(input[1]);
            if (high < 0 || low < 0) {
                return false;
            }
            value = (char)((high << 4) | low);
            input += 2;
        }
        if (value == '\0' || size == capacity - 1) {
            return false;
        }
        out[size++] = value;
    }
    out[size] = '\0';
    return true;
}

bool hg_wifi_decode_form(const char *body, size_t length, HgWifiCredentials *out)
{
    HgWifiCredentials decoded = {0};
    const char *end = body + length;
    const char *separator = memchr(body, '&', length);
    if (!separator || memchr(separator + 1, '&', (size_t)(end - separator - 1))) {
        return false;
    }
    /* 表单字段固定，JS 按此顺序发送，值中的 & 和 = 由 URLSearchParams 编码。 */
    if (separator - body < 5 || memcmp(body, "ssid=", 5) != 0 ||
        end - separator < 10 || memcmp(separator + 1, "password=", 9) != 0 ||
        !decode_value(body + 5, separator, decoded.ssid, sizeof(decoded.ssid)) ||
        !decode_value(separator + 10, end, decoded.password, sizeof(decoded.password)) ||
        !hg_wifi_credentials_valid(&decoded)) {
        return false;
    }
    *out = decoded;
    return true;
}
