#include "captive_dns.h"

#include <string.h>

size_t hg_captive_dns_reply(uint8_t *packet, size_t received, size_t capacity,
                           const uint8_t ip[4])
{
    const size_t header = 12;
    if (received < header || received > capacity || (packet[2] & 0xFAU) != 0 ||
        packet[4] != 0 || packet[5] != 1) {
        return 0;
    }

    /* 普通查询的问题只有一个，名称以长度标签和一个零字节组成。 */
    size_t end = header;
    for (;;) {
        if (end == received) {
            return 0;
        }
        const uint8_t count = packet[end++];
        if (count == 0) {
            break;
        }
        if (count > 63 || count > received - end || end - header + count >= 255) {
            return 0;
        }
        end += count;
    }
    if (received - end < 4 || packet[end + 2] != 0 || packet[end + 3] != 1) {
        return 0;
    }
    const int answer = packet[end] == 0 && packet[end + 1] == 1;
    end += 4;
    if (answer && capacity - end < 16) {
        return 0;
    }

    packet[2] = 0x80U | (packet[2] & 1U);
    packet[3] = 0;
    memset(packet + 6, 0, 6);
    if (answer) {
        /* 指向原问题名称。TTL 为 0，手机切换回路由器后不会沿用热点地址。 */
        static const uint8_t record[] = {0xC0, 0x0C, 0, 1, 0, 1, 0, 0, 0, 0, 0, 4};
        packet[7] = 1;
        memcpy(packet + end, record, sizeof(record));
        memcpy(packet + end + sizeof(record), ip, 4);
        end += sizeof(record) + 4;
    }
    return end;
}
