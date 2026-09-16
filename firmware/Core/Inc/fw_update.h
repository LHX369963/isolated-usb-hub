#ifndef FW_UPDATE_H
#define FW_UPDATE_H

#include <stdint.h>

/* Single executable image with a non-executable staging area. */
#define FW_MAGIC        0x53544147UL
#define FW_META_BASE    0x08007C00UL
#define FW_APP_BASE     0x08000400UL
#define FW_STAGE_BASE   0x08004000UL
#define FW_STAGE_SIZE   0x00003C00UL
#define FW_STAGE_PAGES  15U

void FW_UpdateBegin(const uint8_t *payload, uint16_t length,
                    uint8_t *status);
void FW_UpdateData(const uint8_t *payload, uint16_t length,
                   uint8_t *status);
void FW_UpdateEnd(uint8_t *status);

#endif
