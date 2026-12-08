#ifdef NDEBUG
#undef NDEBUG
#endif
#include <assert.h>
#include <string.h>

#include "captive_dns.h"

int main(void)
{
    static const uint8_t query[] = {
        0x12, 0x34, 0x01, 0, 0, 1, 0, 0, 0, 0, 0, 0,
        7, 'g', 's', 't', 'a', 't', 'i', 'c', 3, 'c', 'o', 'm', 0, 0, 1, 0, 1
    };
    static const uint8_t address[] = {192, 168, 4, 1};
    uint8_t packet[64];
    memcpy(packet, query, sizeof(query));
    size_t count = hg_captive_dns_reply(packet, sizeof(query), sizeof(packet), address);
    assert(count == sizeof(query) + 16);
    assert(packet[0] == 0x12 && packet[1] == 0x34 && packet[2] == 0x81 && packet[7] == 1);
    assert(packet[sizeof(query)] == 0xC0 && packet[sizeof(query) + 1] == 0x0C);
    assert(memcmp(packet + count - sizeof(address), address, sizeof(address)) == 0);

    memcpy(packet, query, sizeof(query));
    packet[sizeof(query) - 3] = 28;
    assert(hg_captive_dns_reply(packet, sizeof(query), sizeof(packet), address) == sizeof(query));
    assert(packet[7] == 0);

    memcpy(packet, query, sizeof(query));
    packet[11] = 1;
    memset(packet + sizeof(query), 0, 11);
    assert(hg_captive_dns_reply(packet, sizeof(query) + 11, sizeof(packet), address) == sizeof(query) + 16);
    assert(packet[11] == 0);

    memcpy(packet, query, sizeof(query));
    assert(!hg_captive_dns_reply(packet, sizeof(query) - 1, sizeof(packet), address));
    assert(!hg_captive_dns_reply(packet, sizeof(query), sizeof(query), address));
    packet[12] = 0xC0;
    assert(!hg_captive_dns_reply(packet, sizeof(query), sizeof(packet), address));
    packet[5] = 2;
    assert(!hg_captive_dns_reply(packet, sizeof(query), sizeof(packet), address));
    return 0;
}
