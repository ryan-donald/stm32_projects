#ifndef BSP_CAN_H
#define BSP_CAN_H

#include "fdcan.h"

extern fdcan_t can1;

void can1_init(uint32_t baud);

#endif
