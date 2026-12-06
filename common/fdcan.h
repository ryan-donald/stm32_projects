#ifndef FDCAN_H
#define FDCAN_H

#include <stdint.h>
#include "bsp.h"

typedef struct
{
    uint16_t id;
    uint8_t dlc;
    uint8_t data[8];
} fdcan_frame_t;

typedef struct
{
    FDCAN_GlobalTypeDef *can_registers;
    IRQn_Type irq;
    uint32_t ker_clk;                   // kernel clock [Hz]
    uint32_t msg_ram_offset;            // word offset in SRAMCAN_BASE
} fdcan_config_t;

typedef struct
{
    const fdcan_config_t *config;
    fdcan_frame_t latest;
    uint32_t rx_count;
} fdcan_t;


void fdcan_init(fdcan_t *can, uint32_t baud);
void fdcan_set_filter(fdcan_t *can, uint16_t id_min, uint16_t id_max);
void fdcan_irq(fdcan_t *can);
uint32_t fdcan_read_irq(fdcan_t *can, fdcan_frame_t *frame);

#endif
