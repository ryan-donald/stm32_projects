#include "bsp.h"
#include "bsp_can.h"

static const fdcan_config_t can1_config = {
    .can_registers = FDCAN1,
    .irq = FDCAN1_IT0_IRQn,
    .ker_clk = 8000000UL,               // hse_ck (ST-LINK MCO)
    .msg_ram_offset = 0U,
};

fdcan_t can1 = {
    .config = &can1_config,
};

// D67 (PD0) = RX (read-only; TX pin not driven)
void can1_init(uint32_t baud)
{
    // enable HSE bypass and select hse_ck for FDCAN
    RCC->CR |= RCC_CR_HSEBYP | RCC_CR_HSEON;
    while (!(RCC->CR & RCC_CR_HSERDY)) { };
    RCC->D2CCIP1R &= ~RCC_D2CCIP1R_FDCANSEL;

    // enable clocks for GPIOD and FDCAN
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIODEN;
    RCC->APB1HENR |= RCC_APB1HENR_FDCANEN;
    (void)RCC->APB1HENR;

    // PD0 (RX) in alternate function mode, AF9 = FDCAN1
    GPIOD->MODER = (GPIOD->MODER & ~GPIO_MODER_MODE0) | GPIO_MODER_MODE0_1;
    GPIOD->AFR[0] = (GPIOD->AFR[0] & ~GPIO_AFRL_AFSEL0) | (9UL << GPIO_AFRL_AFSEL0_Pos);
    GPIOD->PUPDR = (GPIOD->PUPDR & ~GPIO_PUPDR_PUPD0) | GPIO_PUPDR_PUPD0_0;

    fdcan_init(&can1, baud);
}

void FDCAN1_IT0_IRQHandler(void)
{
    fdcan_irq(&can1);
}
