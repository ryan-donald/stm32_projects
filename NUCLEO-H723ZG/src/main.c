#include "stm32h7xx.h"
#include "bsp_uart.h"
#include "bsp_spi.h"
#include "bsp_ism330.h"
#include "bsp_gnss.h"
#include "bsp_can.h"

#define BAUD_RATE   115200         // baud rate for UART
#define SPI_SCK_HZ  2000000        // SPI clock for the ISM330 [Hz]
#define LINE_MAX    64             // line limit [char]
#define WHO_AM_I    0x0F           // ISM330DHCX ID register, reads 0x6B
#define PRINT_MS    50             // sensor print period [ms]
#define CAN_BAUD    500000         // HS-CAN baud rate [bps]
#define CAN_SPD_ID  0x201          // vehicle speed broadcast ID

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

    // enable GPIO for LED
    RCC->AHB4ENR |= RCC_AHB4ENR_GPIOBEN;
    (void)RCC->AHB4ENR;
    // clear MODE0 bits [1:0], then set them to 01 (output)
    GPIOB->MODER = (GPIOB->MODER & ~GPIO_MODER_MODE0) | GPIO_MODER_MODE0_0;

    //SysTick interrupt every 1 ms
    SysTick_Config(SystemCoreClock / 1000);

    uart3_init(BAUD_RATE);
    spi1_init(SPI_SCK_HZ);
    delay_ms(10);

    // print the sensor ID as hex to check the SPI wiring
    uint8_t id = spi_read_reg(&spi1, WHO_AM_I);
    uart_printf(&uart3, "WHO_AM_I = 0x%02X\r\n", id);

    imu_init();
    gnss_init();
    can1_init(CAN_BAUD);
    fdcan_set_filter(&can1, CAN_SPD_ID, CAN_SPD_ID);

    NVIC_SetPriority(SysTick_IRQn, 0);      // SysTick
    NVIC_SetPriority(USART1_IRQn, 1);       // GNSS board
    NVIC_SetPriority(FDCAN1_IT0_IRQn, 2);   // CAN BUS
    NVIC_SetPriority(EXTI15_10_IRQn, 3);    // IMU
    NVIC_SetPriority(USART3_IRQn, 4);       // UART OUT

    uint32_t last_toggle = ticks_ms;

    // char line[LINE_MAX + 1];
    // uint32_t line_len = 0;

    int16_t temp;
    int16_t gyro[3];
    int16_t accel[3];
    uint32_t last_print = ticks_ms;


    while (1)
    {

        // // echoes each character, then repeats the whole line on a new line after Enter
        // if (uart_rx_ready(&uart3))
        // {
        //     char c = uart_getc(&uart3);

        //     // on newline, print full line received
        //     if (c == '\r')
        //     {
        //         line[line_len] = '\0';
        //         uart_printf(&uart3, "\r\n%s\r\n", line);
        //         line_len = 0;
        //     }
        //     // if not a newline, echo character and add to line
        //     else if (c != '\n')
        //     {
        //         uart_write(&uart3, (const uint8_t *)&c, 1);
        //         if (line_len < LINE_MAX)
        //         {
        //             line[line_len++] = c;
        //         }
        //     }
        // }



        // print the latest IMU sample and CAN frame every PRINT_MS
        if ((ticks_ms - last_print) >= PRINT_MS)
        {
            uint32_t now = ticks_ms;
            uint32_t samples = ism330_read_irq(&imu, &temp, gyro, accel);
            if (samples > 0)
            {
                uart_printf(&uart3,
                            "imu ms=%lu  n=%lu  ax=%ld  ay=%ld  az=%ld mg  gx=%ld  gy=%ld  gz=%ld mdps  t=%ld mdegC\r\n",
                            now, samples,
                            (int32_t)accel[0] * ISM330_ACCEL_UG / 1000,
                            (int32_t)accel[1] * ISM330_ACCEL_UG / 1000,
                            (int32_t)accel[2] * ISM330_ACCEL_UG / 1000,
                            (int32_t)gyro[0] * ISM330_GYRO_UDPS / 1000,
                            (int32_t)gyro[1] * ISM330_GYRO_UDPS / 1000,
                            (int32_t)gyro[2] * ISM330_GYRO_UDPS / 1000,
                            ISM330_TEMP_ZERO * 1000 + (int32_t)temp * 1000 / ISM330_TEMP_LSB);
            }

            fdcan_frame_t can_frame;
            uint32_t can_frames = fdcan_read_irq(&can1, &can_frame);
            if (can_frames > 0 && can_frame.dlc == 8)
            {
                uint16_t speed_x100 = ((uint16_t)can_frame.data[4] << 8) | can_frame.data[5];
                uart_printf(&uart3,
                            "can ms=%lu  n=%lu  id=0x%03X  raw=%02X %02X %02X %02X %02X %02X %02X %02X  speed=%u.%02u km/h\r\n",
                            now, can_frames, can_frame.id,
                            can_frame.data[0], can_frame.data[1], can_frame.data[2], can_frame.data[3],
                            can_frame.data[4], can_frame.data[5], can_frame.data[6], can_frame.data[7],
                            speed_x100 / 100U, speed_x100 % 100U);
            }
            last_print += PRINT_MS;
        }

        // print over UART each GNSS fix
        if (nmea_poll(&gnss))
        {
            uart_printf(&uart3,
                        "gnss ms=%lu  n=%lu  t=%lu ms  q=%u  sats=%u  hdop=%lu"
                        "  spd=%lu.%02lu km/h  cog=%lu.%02lu"
                        "  lat=%ld  lon=%ld  alt=%ld mm  bad=%lu\r\n",
                        ticks_ms, gnss.fix_count, gnss.fix.time_ms,
                        gnss.fix.quality, gnss.fix.satellites, gnss.fix.hdop,
                        gnss.fix.speed_x100 / 100U, gnss.fix.speed_x100 % 100U,
                        gnss.fix.cog_x100 / 100U, gnss.fix.cog_x100 % 100U,
                        gnss.fix.lat, gnss.fix.lon, gnss.fix.alt_mm, gnss.bad_count);
        }

        // toggle LED every 1000 ms without blocking
        if ((ticks_ms - last_toggle) >= 1000)
        {
            GPIOB->ODR ^= (1<<0);
            last_toggle += 1000;
        }
    }
}