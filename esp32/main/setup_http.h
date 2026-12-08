#ifndef HG_SETUP_HTTP_H
#define HG_SETUP_HTTP_H

#include <stdbool.h>
#include "esp_http_server.h"

bool hg_setup_request_is_direct(httpd_req_t *request);
esp_err_t hg_setup_register_routes(httpd_handle_t server);

#endif
