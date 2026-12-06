#include "fdcan.h"

// word offsets in Message RAM: [0] 1 std filter, [1..16] 4 Rx FIFO 0 elems
#define RX_FIFO0_OFFSET 1U
#define RX_FIFO0_ELEMS  4U
#define ELEM_WORDS      4U

#define ELEM_STDID_POS  18U
#define ELEM_STDID_MSK  (0x7FFUL << ELEM_STDID_POS)
#define ELEM_DLC_POS    16U
#define ELEM_DLC_MSK    (0xFUL << ELEM_DLC_POS)
#define SFEC_FIFO0      (1UL << 27)     // range filter, store in Rx FIFO 0
#define GFC_REJECT      2UL

static volatile uint32_t *msg_ram(const fdcan_t *can, uint32_t word_offset)
{
    return (volatile uint32_t *)SRAMCAN_BASE + can->config->msg_ram_offset + word_offset;
}

static void enter_init(FDCAN_GlobalTypeDef *regs)
{
    regs->CCCR |= FDCAN_CCCR_INIT;
    while (!(regs->CCCR & FDCAN_CCCR_INIT)) { };
    regs->CCCR |= FDCAN_CCCR_CCE;
}

static void leave_init(FDCAN_GlobalTypeDef *regs)
{
    regs->CCCR &= ~FDCAN_CCCR_INIT;
    while (regs->CCCR & FDCAN_CCCR_INIT) { };
}

void fdcan_init(fdcan_t *can, uint32_t baud)
{
    FDCAN_GlobalTypeDef *regs = can->config->can_registers;
    uint32_t base = can->config->msg_ram_offset;

    can->rx_count = 0U;

    regs->CCCR &= ~FDCAN_CCCR_CSR;
    while (regs->CCCR & FDCAN_CCCR_CSA) { };
    enter_init(regs);

    // classic CAN, read-only bus monitoring mode (no TX, ACK, or error frames)
    regs->CCCR = (regs->CCCR & ~(FDCAN_CCCR_FDOE | FDCAN_CCCR_BRSE | FDCAN_CCCR_TEST))
               | FDCAN_CCCR_MON;

    // 16 TQ/bit, 87.5% sample point (1 sync + 13 seg1 + 2 seg2, SJW 2)
    uint32_t brp = can->config->ker_clk / (baud * 16U);
    regs->NBTP = (1UL << FDCAN_NBTP_NSJW_Pos)
               | ((brp - 1U) << FDCAN_NBTP_NBRP_Pos)
               | (12UL << FDCAN_NBTP_NTSEG1_Pos)
               | (1UL << FDCAN_NBTP_NTSEG2_Pos);

    // accept standard data frames into Rx FIFO 0, reject extended and remote
    regs->GFC = (GFC_REJECT << FDCAN_GFC_ANFE_Pos) | FDCAN_GFC_RRFS | FDCAN_GFC_RRFE;
    regs->SIDFC = base << FDCAN_SIDFC_FLSSA_Pos;
    regs->XIDFC = 0U;

    // Rx FIFO 0 in overwrite mode
    regs->RXF0C = FDCAN_RXF0C_F0OM
                | ((base + RX_FIFO0_OFFSET) << FDCAN_RXF0C_F0SA_Pos)
                | (RX_FIFO0_ELEMS << FDCAN_RXF0C_F0S_Pos);
    regs->RXF1C = 0U;
    regs->RXBC = 0U;
    regs->RXESC = 0U;
    regs->TXBC = 0U;
    regs->TXEFC = 0U;

    // Rx FIFO 0 new message interrupt on line 0
    regs->IR = FDCAN_IR_RF0N;
    regs->ILS = 0U;
    regs->IE = FDCAN_IE_RF0NE;
    regs->ILE = FDCAN_ILE_EINT0;

    leave_init(regs);
    NVIC_EnableIRQ(can->config->irq);
}

void fdcan_set_filter(fdcan_t *can, uint16_t id_min, uint16_t id_max)
{
    FDCAN_GlobalTypeDef *regs = can->config->can_registers;

    enter_init(regs);
    *msg_ram(can, 0U) = SFEC_FIFO0 | ((uint32_t)id_min << 16) | id_max;
    regs->SIDFC = (can->config->msg_ram_offset << FDCAN_SIDFC_FLSSA_Pos)
                | (1UL << FDCAN_SIDFC_LSS_Pos);
    regs->GFC = (GFC_REJECT << FDCAN_GFC_ANFS_Pos)
              | (GFC_REJECT << FDCAN_GFC_ANFE_Pos)
              | FDCAN_GFC_RRFS | FDCAN_GFC_RRFE;
    __DMB();
    leave_init(regs);
}

void fdcan_irq(fdcan_t *can)
{
    FDCAN_GlobalTypeDef *regs = can->config->can_registers;
    regs->IR = FDCAN_IR_RF0N;

    while (((regs->RXF0S & FDCAN_RXF0S_F0FL) >> FDCAN_RXF0S_F0FL_Pos) > 0U)
    {
        uint32_t idx = (regs->RXF0S & FDCAN_RXF0S_F0GI) >> FDCAN_RXF0S_F0GI_Pos;
        volatile uint32_t *elem = msg_ram(can, RX_FIFO0_OFFSET + idx * ELEM_WORDS);

        uint32_t r0 = elem[0];
        uint32_t r1 = elem[1];
        uint32_t w0 = elem[2];
        uint32_t w1 = elem[3];

        __DMB();
        regs->RXF0A = idx;

        can->latest.id = (uint16_t)((r0 & ELEM_STDID_MSK) >> ELEM_STDID_POS);
        can->latest.dlc = (uint8_t)((r1 & ELEM_DLC_MSK) >> ELEM_DLC_POS);
        can->latest.data[0] = (uint8_t)(w0);
        can->latest.data[1] = (uint8_t)(w0 >> 8);
        can->latest.data[2] = (uint8_t)(w0 >> 16);
        can->latest.data[3] = (uint8_t)(w0 >> 24);
        can->latest.data[4] = (uint8_t)(w1);
        can->latest.data[5] = (uint8_t)(w1 >> 8);
        can->latest.data[6] = (uint8_t)(w1 >> 16);
        can->latest.data[7] = (uint8_t)(w1 >> 24);
        can->rx_count++;
    }
}

uint32_t fdcan_read_irq(fdcan_t *can, fdcan_frame_t *frame)
{
    __disable_irq();
    *frame = can->latest;
    uint32_t count = can->rx_count;
    can->rx_count = 0U;
    __enable_irq();
    return count;
}
