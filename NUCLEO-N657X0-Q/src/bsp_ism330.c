#include "bsp.h"
#include "bsp_spi.h"
#include "bsp_ism330.h"

#define EXTI_PORT_H 7                  // EXTICR port index, PA = 0

static uint8_t imu_sample[ISM330_SAMPLE_SIZE];            // latest raw temp, gyro, accel registers, written by the interrupt

static const ism330_config_t imu_config = {
    .spi = &spi5,
    .irq = EXTI9_IRQn,                 // INT1 on PH9, Arduino D15
    .sample = imu_sample,
};

ism330_t imu = {
    .config = &imu_config,
    .sample_count = 0,                 // samples read since the last ism330_read_irq
};

void imu_init(void)
{
    // enable clocks for GPIOH and PWR
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOHEN | RCC_AHB4ENR_PWREN;
    (void)RCC->AHB4ENR;

    // enable the VDDIO4 supply for PH9 (Arduino D15)
    PWR->SVMCR1 |= PWR_SVMCR1_VDDIO4SV;

    // PH9 (INT1) as input
    GPIOH->MODER &= ~GPIO_MODER_MODE9;

    // EXTI9 from port H, interrupt on rising edge
    EXTI->EXTICR[2] = (EXTI->EXTICR[2] & ~EXTI_EXTICR3_EXTI9) | (EXTI_PORT_H << EXTI_EXTICR3_EXTI9_Pos);
    EXTI->RTSR1 |= EXTI_RTSR1_RT9;
    EXTI->IMR1 |= EXTI_IMR1_IM9;

    ism330_init(&imu);
    ism330_irq_init(&imu);
}

void EXTI9_IRQHandler(void)
{
    EXTI->RPR1 = EXTI_RPR1_RPIF9;
    ism330_irq(&imu);
}
