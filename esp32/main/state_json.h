#ifndef HG_GATEWAY_STATE_JSON_H
#define HG_GATEWAY_STATE_JSON_H

#include "telemetry.h"

typedef struct {
    bool direct;
    char ip[16];
    bool has_rssi;
    int rssi_dbm;
} HgNetwork;

size_t hg_state_json(char *buffer, size_t capacity, const HgSnapshot *state,
                     const HgNetwork *network, uint32_t now_ms);

#endif
