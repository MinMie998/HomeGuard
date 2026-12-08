#include "portal_dns.h"

#include <errno.h>
#include <string.h>

#include "esp_log.h"
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "lwip/sockets.h"

#include "captive_dns.h"
#include "wifi_setup.h"

static const char *const TAG = "portal_dns";

static void listen_for_queries(esp_netif_t *portal, esp_netif_ip_info_t ip)
{
    const int fd = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (fd < 0) {
        ESP_LOGW(TAG, "DNS socket: errno %d", errno);
        return;
    }
    struct ifreq interface = {0};
    const struct sockaddr_in address = {
        .sin_family = AF_INET, .sin_port = htons(53), .sin_addr.s_addr = ip.ip.addr
    };
    const struct timeval timeout = {.tv_sec = 1};
    if (esp_netif_get_netif_impl_name(portal, interface.ifr_name) != ESP_OK ||
        setsockopt(fd, SOL_SOCKET, SO_BINDTODEVICE, &interface, sizeof(interface)) != 0 ||
        setsockopt(fd, SOL_SOCKET, SO_RCVTIMEO, &timeout, sizeof(timeout)) != 0 ||
        bind(fd, (const struct sockaddr *)&address, sizeof(address)) != 0) {
        ESP_LOGW(TAG, "DNS bind: errno %d", errno);
        close(fd);
        return;
    }

    ESP_LOGI(TAG, "Captive DNS listening on " IPSTR, IP2STR(&ip.ip));
    uint8_t answer_ip[4];
    memcpy(answer_ip, &ip.ip.addr, sizeof(answer_ip));
    while (hg_wifi_is_portal_ip(ip.ip)) {
        uint8_t packet[512];
        struct sockaddr_in sender;
        socklen_t sender_size = sizeof(sender);
        const int received = recvfrom(fd, packet, sizeof(packet), 0,
                                      (struct sockaddr *)&sender, &sender_size);
        if (received < 0) {
            if (errno == EAGAIN || errno == EWOULDBLOCK || errno == EINTR) {
                continue;
            }
            break;
        }
        if (sender.sin_family != AF_INET || sender.sin_addr.s_addr == 0 ||
            (sender.sin_addr.s_addr & ip.netmask.addr) != (ip.ip.addr & ip.netmask.addr) ||
            !hg_wifi_is_portal_ip(ip.ip)) {
            continue;
        }
        const size_t size = hg_captive_dns_reply(packet, (size_t)received, sizeof(packet), answer_ip);
        if (size) {
            (void)sendto(fd, packet, size, 0, (const struct sockaddr *)&sender, sender_size);
        }
    }
    close(fd);
}

static void portal_dns_worker(void *arg)
{
    esp_netif_t *portal = arg;
    for (;;) {
        esp_netif_ip_info_t ip;
        if (esp_netif_get_ip_info(portal, &ip) == ESP_OK && hg_wifi_is_portal_ip(ip.ip)) {
            listen_for_queries(portal, ip);
        }
        vTaskDelay(pdMS_TO_TICKS(250));
    }
}

esp_err_t hg_portal_dns_start(esp_netif_t *portal_netif)
{
    esp_netif_ip_info_t ip;
    esp_err_t error = esp_netif_get_ip_info(portal_netif, &ip);
    if (error != ESP_OK) {
        return error;
    }
    esp_netif_dns_info_t dns = {.ip = {.type = ESP_IPADDR_TYPE_V4, .u_addr.ip4 = ip.ip}};
    error = esp_netif_set_dns_info(portal_netif, ESP_NETIF_DNS_MAIN, &dns);
    if (error != ESP_OK) {
        return error;
    }
    uint8_t offer_dns = 1;
    error = esp_netif_dhcps_option(portal_netif, ESP_NETIF_OP_SET, ESP_NETIF_DOMAIN_NAME_SERVER,
                                  &offer_dns, sizeof(offer_dns));
    if (error != ESP_OK) {
        return error;
    }
    return xTaskCreate(portal_dns_worker, "portal_dns", 3072, portal_netif, 4, NULL) == pdPASS
        ? ESP_OK : ESP_ERR_NO_MEM;
}
