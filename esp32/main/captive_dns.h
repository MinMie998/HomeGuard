#ifndef HG_CAPTIVE_DNS_H
#define HG_CAPTIVE_DNS_H

#include <stddef.h>
#include <stdint.h>

/* 将单问题 DNS 请求原地改为配网热点的回复，返回 0 表示丢弃。 */
size_t hg_captive_dns_reply(uint8_t *packet, size_t received, size_t capacity,
                           const uint8_t ip[4]);

#endif
