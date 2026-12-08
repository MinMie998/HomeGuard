#ifndef HOMEGUARD_BRIDGE_H
#define HOMEGUARD_BRIDGE_H

#include "esp_partition.h"
#include "ota.h"

const char *Bridge_Update(const esp_partition_t *partition, const OtaPackage *package, uint32_t *active_slot);
const char *Bridge_CheckVersion(uint32_t version, OtaReply *reply);
void Bridge_Init(void);

#endif
