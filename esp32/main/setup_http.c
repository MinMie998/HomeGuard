#include "setup_http.h"

#include <stdio.h>
#include <string.h>

#include "lwip/sockets.h"
#include "wifi_setup.h"

extern const char portal_start[] asm("_binary_setup_html_start");
extern const char portal_end[] asm("_binary_setup_html_end");

static esp_ip4_addr_t local_address(httpd_req_t *request)
{
    struct sockaddr_storage address = {0};
    socklen_t size = sizeof(address);
    esp_ip4_addr_t ip = {0};
    if (getsockname(httpd_req_to_sockfd(request), (struct sockaddr *)&address, &size) == 0) {
        if (address.ss_family == AF_INET) {
            ip.addr = ((const struct sockaddr_in *)&address)->sin_addr.s_addr;
#if LWIP_IPV6
        } else if (address.ss_family == AF_INET6) {
            const struct in6_addr *inet6 = &((const struct sockaddr_in6 *)&address)->sin6_addr;
            if (IN6_IS_ADDR_V4MAPPED(inet6)) {
                memcpy(&ip.addr, inet6->s6_addr + 12, sizeof(ip.addr));
            }
#endif
        }
    }
    return ip;
}

bool hg_setup_request_is_direct(httpd_req_t *request)
{
    return hg_wifi_is_portal_ip(local_address(request));
}

static bool portal_request(httpd_req_t *request)
{
    const esp_ip4_addr_t ip = local_address(request);
    if (!hg_wifi_is_portal_ip(ip)) {
        return false;
    }
    /* 仅接受访问热点实际地址的请求，拒绝路由器接口或其他 Host。 */
    char host[24];
    char address[20];
    if (httpd_req_get_hdr_value_str(request, "Host", host, sizeof(host)) != ESP_OK) {
        return false;
    }
    snprintf(address, sizeof(address), IPSTR, IP2STR(&ip));
    if (strcmp(host, address) == 0) {
        return true;
    }
    snprintf(address, sizeof(address), IPSTR ":80", IP2STR(&ip));
    return strcmp(host, address) == 0;
}

static esp_err_t send_json(httpd_req_t *request, const char *status, const char *json)
{
    httpd_resp_set_status(request, status);
    httpd_resp_set_type(request, "application/json");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    return httpd_resp_sendstr(request, json);
}

static esp_err_t redirect_to_setup(httpd_req_t *request)
{
    const esp_ip4_addr_t ip = local_address(request);
    if (!hg_wifi_is_portal_ip(ip)) {
        return httpd_resp_send_404(request);
    }

    /* 手机的联网探测访问任意 HTTP 主机时，统一跳到热点的配网页。 */
    char location[24];
    snprintf(location, sizeof(location), "http://" IPSTR "/", IP2STR(&ip));
    httpd_resp_set_status(request, "302 Found");
    httpd_resp_set_hdr(request, "Location", location);
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    return httpd_resp_sendstr(request, "Open the HomeGuard setup page.");
}

static esp_err_t portal_not_found(httpd_req_t *request, httpd_err_code_t error)
{
    (void)error;
    return request->method == HTTP_GET ? redirect_to_setup(request) : httpd_resp_send_404(request);
}

static esp_err_t show_page(httpd_req_t *request)
{
    if (!portal_request(request)) {
        return redirect_to_setup(request);
    }
    httpd_resp_set_type(request, "text/html; charset=utf-8");
    httpd_resp_set_hdr(request, "Cache-Control", "no-store");
    httpd_resp_set_hdr(request, "Content-Security-Policy",
        "default-src 'none'; script-src 'unsafe-inline'; style-src 'unsafe-inline'; "
        "connect-src 'self'; form-action 'self'; base-uri 'none'; frame-ancestors 'none'");
    /* EMBED_TXTFILES 在结尾补 NUL，HTTP 响应只发送正文。 */
    return httpd_resp_send(request, portal_start, portal_end - portal_start - 1);
}

static esp_err_t setup_status(httpd_req_t *request)
{
    if (!portal_request(request)) {
        return httpd_resp_send_404(request);
    }
    static const char *const phase_names[] = {"waiting", "connecting", "connected", "failed"};
    HgWifiStatus state;
    hg_wifi_get_status(&state);
    char ip[20] = "null";
    char error[32] = "null";
    if (state.station_ip.addr) {
        snprintf(ip, sizeof(ip), "\"" IPSTR "\"", IP2STR(&state.station_ip));
    }
    if (state.error) {
        snprintf(error, sizeof(error), "\"%s\"", state.error);
    }
    char json[128];
    snprintf(json, sizeof(json), "{\"phase\":\"%s\",\"ip\":%s,\"error\":%s}",
             phase_names[state.phase], ip, error);
    return send_json(request, "200 OK", json);
}

static bool is_setup_action(httpd_req_t *request)
{
    char action[8];
    return httpd_req_get_hdr_value_str(request, "X-HomeGuard-Setup", action, sizeof(action)) == ESP_OK &&
           strcmp(action, "1") == 0;
}

static esp_err_t scan_networks(httpd_req_t *request)
{
    if (!portal_request(request)) {
        return httpd_resp_send_404(request);
    }
    if (request->method == HTTP_POST) {
        if (!is_setup_action(request) || request->content_len != 0) {
            return send_json(request, "403 Forbidden", "{\"error\":\"invalid_request\"}");
        }
        if (!hg_wifi_request_scan()) {
            return send_json(request, "409 Conflict", "{\"error\":\"busy\"}");
        }
    }
    HgWifiScan scan;
    char json[768];
    hg_wifi_get_scan(&scan);
    if (!hg_wifi_scan_json(json, sizeof(json), &scan)) {
        return httpd_resp_send_err(request, HTTPD_500_INTERNAL_SERVER_ERROR, "Snapshot too large");
    }
    return send_json(request, request->method == HTTP_POST ? "202 Accepted" : "200 OK", json);
}

static esp_err_t submit_credentials(httpd_req_t *request)
{
    if (!portal_request(request)) {
        return httpd_resp_send_404(request);
    }
    char header[40];
    if (!is_setup_action(request)) {
        return send_json(request, "403 Forbidden", "{\"error\":\"invalid_request\"}");
    }
    if (httpd_req_get_hdr_value_str(request, "Content-Type", header, sizeof(header)) != ESP_OK ||
        strcmp(header, "application/x-www-form-urlencoded") != 0) {
        return send_json(request, "415 Unsupported Media Type", "{\"error\":\"invalid_request\"}");
    }

    char body[320];
    if (request->content_len > sizeof(body) || request->content_len == 0) {
        return send_json(request, "400 Bad Request", "{\"error\":\"invalid_credentials\"}");
    }
    size_t received = 0;
    while (received < request->content_len) {
        const int count = httpd_req_recv(request, body + received, request->content_len - received);
        if (count <= 0) {
            return ESP_FAIL;
        }
        received += (size_t)count;
    }
    HgWifiCredentials credentials;
    if (!hg_wifi_decode_form(body, received, &credentials)) {
        return send_json(request, "400 Bad Request", "{\"error\":\"invalid_credentials\"}");
    }
    if (!hg_wifi_submit(&credentials)) {
        return send_json(request, "409 Conflict", "{\"error\":\"busy\"}");
    }
    return send_json(request, "202 Accepted", "{\"phase\":\"connecting\"}");
}

esp_err_t hg_setup_register_routes(httpd_handle_t server)
{
    const httpd_uri_t routes[] = {
        {.uri = "/", .method = HTTP_GET, .handler = show_page},
        {.uri = "/api/setup", .method = HTTP_GET, .handler = setup_status},
        {.uri = "/api/setup", .method = HTTP_POST, .handler = submit_credentials},
        {.uri = "/api/setup/networks", .method = HTTP_GET, .handler = scan_networks},
        {.uri = "/api/setup/networks", .method = HTTP_POST, .handler = scan_networks},
    };
    for (size_t i = 0; i < sizeof(routes) / sizeof(routes[0]); ++i) {
        const esp_err_t error = httpd_register_uri_handler(server, &routes[i]);
        if (error != ESP_OK) {
            return error;
        }
    }
    return httpd_register_err_handler(server, HTTPD_404_NOT_FOUND, portal_not_found);
}
