#ifndef SWITCH_CONTROL_H
#define SWITCH_CONTROL_H

#include <stdint.h>

#define SWITCH_COUNT 6U
#define SWITCH_ALL_MASK 0x3FU

void SwitchControl_Init(void);
/* Advance the non-blocking power-up sequence, if it is active. */
void SwitchControl_Service(void);
void SwitchControl_SetMask(uint8_t mask);
uint8_t SwitchControl_GetMask(void);
int SwitchControl_SetPort(uint8_t port, uint8_t enabled);

#endif
