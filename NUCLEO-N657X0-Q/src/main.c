#include "stm32n6xx.h"
#include "bsp_clock.h"
#include "bsp_uart.h"
#include "bsp_spi.h"
#include "bsp_ism330.h"
#include "bsp_csi.h"
#include "bsp_vl53l9.h"
#include "vl53l9_frame.h"
#include "vl53l9_stream.h"

#define BAUD_RATE   4000000        // baud rate for UART
#define MIN_AMPLITUDE 64           // zones below this amplitude are sent as no target
#define SPI_SCK_HZ  2000000        // SPI clock for the ISM330 [Hz]
#define WHO_AM_I    0x0F           // ISM330DHCX ID register, reads 0x6B
#define PRINT_MS    100            // sensor print period [ms]

static volatile uint32_t ticks_ms;

void SysTick_Handler(void)
{
    ticks_ms++;
}

void delay_ms(uint32_t delay)
{
    uint32_t start = ticks_ms;
    while((ticks_ms - start) < delay) { };
}

int main(void)
{
    clock_init();
    SCB_EnableICache();

    // enable GPIO for LED, green LD on PG0
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOGEN;
    (void)RCC->AHB4ENR;
    // clear MODE0 bits [1:0], then set them to 01 (output)
    GPIOG->MODER = (GPIOG->MODER & ~GPIO_MODER_MODE0) | GPIO_MODER_MODE0_0;

    // SysTick interrupt every 1 ms
    SystemCoreClockUpdate();
    SysTick_Config(SystemCoreClock / 1000);

    uart1_init(BAUD_RATE);
    spi5_init(SPI_SCK_HZ);
    delay_ms(10);

    // print the sensor ID as hex to check the SPI wiring
    uint8_t id = spi_read_reg(&spi5, WHO_AM_I);
    uart_printf(&uart1, "WHO_AM_I = 0x%02X\r\n", id);

    imu_init();

    // boot the VL53L9, arm the CSI receiver and start ranging
    int ret = tof_init();
    if (ret != 0)
    {
        uart_printf(&uart1, "tof_init = %d at %s\r\n", ret, tof_failed_step);
    }
    else
    {
        uart_printf(&uart1, "tof_init = %d\r\n", ret);
    }

    uint32_t last_frames = ticks_ms;
    uint32_t frames = 0;

    uint32_t last_toggle = ticks_ms;

    int16_t temp;
    int16_t gyro[3];
    int16_t accel[3];
    uint32_t last_print = ticks_ms;

    while(1)
    {
        // print the latest sample as accel in mg, gyro in mdps and temp in mdegC every PRINT_MS,
        // and how many samples the interrupt read since the last print
        if ((ticks_ms - last_print) >= PRINT_MS)
        {
            uint32_t samples = ism330_read_irq(&imu, &temp, gyro, accel);
            uart_printf(&uart1,
                        "n=%lu  ax=%ld  ay=%ld  az=%ld mg  gx=%ld  gy=%ld  gz=%ld mdps  t=%ld mdegC\r\n",
                        samples,
                        (int32_t)accel[0] * ISM330_ACCEL_UG / 1000,
                        (int32_t)accel[1] * ISM330_ACCEL_UG / 1000,
                        (int32_t)accel[2] * ISM330_ACCEL_UG / 1000,
                        (int32_t)gyro[0] * ISM330_GYRO_UDPS / 1000,
                        (int32_t)gyro[1] * ISM330_GYRO_UDPS / 1000,
                        (int32_t)gyro[2] * ISM330_GYRO_UDPS / 1000,
                        ISM330_TEMP_ZERO * 1000 + (int32_t)temp * 1000 / ISM330_TEMP_LSB);
            last_print += PRINT_MS;
        }

        // toggle LED every 1000 ms without blocking
        if ((ticks_ms - last_toggle) >= 1000)
        {
            GPIOG->ODR ^= (1<<0);
            last_toggle += 1000;
        }

        if ((ticks_ms - last_frames) >= 1000)
        {
            uint32_t count = csi.frame_count;
            uart_printf(&uart1, "frames/s=%lu  errors=%lu  bytes=%lu\r\n",
                        count - frames, csi.errors,
                        vl53l9_frame_lines(tof_ranging.binning, tof_ranging.dss) * VL53L9_CSI_LINE_SIZE);
            frames = count;
            last_frames += 1000;
        }

        const uint8_t *frame = csi_get_frame(&csi);
        if (frame != NULL)
        {
            // the frame stays valid until the next csi_get_frame
            vl53l9_stream_frame(&uart1, frame, tof_ranging.binning, tof_ranging.dss, MIN_AMPLITUDE, 0,
                                csi.errors);
        }
    }
}
