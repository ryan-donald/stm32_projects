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

static void uart_put_hex(uart_t *uart, uint32_t v, uint8_t digits)
{
    const char hex[] = "0123456789ABCDEF";
    while (digits-- > 0)
    {
        uart_putc(uart, hex[(v >> (digits * 4)) & 0x0F]);
    }
}

static void uart_put_x100(uart_t *uart, uint32_t v)
{
    uart_put_int(uart, (int32_t)(v / 100U));
    uart_putc(uart, '.');
    if ((v % 100U) < 10U)
    {
        uart_putc(uart, '0');
    }
    uart_put_int(uart, (int32_t)(v % 100U));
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
    uart_puts(&uart3, "WHO_AM_I = 0x");
    uart_put_hex(&uart3, id, 2);
    uart_puts(&uart3, "\r\n");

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
        //         uart_puts(&uart3, "\r\n");
        //         uart_puts(&uart3, line);
        //         uart_puts(&uart3, "\r\n");
        //         line_len = 0;
        //     }
        //     // if not a newline, echo character and add to line
        //     else if (c != '\n')
        //     {
        //         uart_putc(&uart3, c);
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
                uart_puts(&uart3, "imu ms=");
                uart_put_int(&uart3, (int32_t)now);
                uart_puts(&uart3, "  n=");
                uart_put_int(&uart3, (int32_t)samples);
                uart_puts(&uart3, "  ax=");
                uart_put_int(&uart3, (int32_t)accel[0] * ISM330_ACCEL_UG / 1000);
                uart_puts(&uart3, "  ay=");
                uart_put_int(&uart3, (int32_t)accel[1] * ISM330_ACCEL_UG / 1000);
                uart_puts(&uart3, "  az=");
                uart_put_int(&uart3, (int32_t)accel[2] * ISM330_ACCEL_UG / 1000);
                uart_puts(&uart3, " mg  gx=");
                uart_put_int(&uart3, (int32_t)gyro[0] * ISM330_GYRO_UDPS / 1000);
                uart_puts(&uart3, "  gy=");
                uart_put_int(&uart3, (int32_t)gyro[1] * ISM330_GYRO_UDPS / 1000);
                uart_puts(&uart3, "  gz=");
                uart_put_int(&uart3, (int32_t)gyro[2] * ISM330_GYRO_UDPS / 1000);
                uart_puts(&uart3, " mdps  t=");
                uart_put_int(&uart3, ISM330_TEMP_ZERO * 1000 + (int32_t)temp * 1000 / ISM330_TEMP_LSB);
                uart_puts(&uart3, " mdegC\r\n");
            }

            fdcan_frame_t can_frame;
            uint32_t can_frames = fdcan_read_irq(&can1, &can_frame);
            if (can_frames > 0 && can_frame.dlc == 8)
            {
                uint16_t speed_x100 = ((uint16_t)can_frame.data[4] << 8) | can_frame.data[5];
                uart_puts(&uart3, "can ms=");
                uart_put_int(&uart3, (int32_t)now);
                uart_puts(&uart3, "  n=");
                uart_put_int(&uart3, (int32_t)can_frames);
                uart_puts(&uart3, "  id=0x");
                uart_put_hex(&uart3, can_frame.id, 3);
                uart_puts(&uart3, "  raw=");
                for (uint8_t i = 0; i < 8; i++)
                {
                    if (i > 0)
                    {
                        uart_putc(&uart3, ' ');
                    }
                    uart_put_hex(&uart3, can_frame.data[i], 2);
                }
                uart_puts(&uart3, "  speed=");
                uart_put_x100(&uart3, speed_x100);
                uart_puts(&uart3, " km/h\r\n");
            }
            last_print += PRINT_MS;
        }

        // print over UART each GNSS fix
        if (nmea_poll(&gnss))
        {
            uart_puts(&uart3, "gnss ms=");
            uart_put_int(&uart3, (int32_t)ticks_ms);
            uart_puts(&uart3, "  n=");
            uart_put_int(&uart3, (int32_t)gnss.fix_count);
            uart_puts(&uart3, "  t=");
            uart_put_int(&uart3, (int32_t)gnss.fix.time_ms);
            uart_puts(&uart3, " ms  q=");
            uart_put_int(&uart3, gnss.fix.quality);
            uart_puts(&uart3, "  sats=");
            uart_put_int(&uart3, gnss.fix.satellites);
            uart_puts(&uart3, "  hdop=");
            uart_put_int(&uart3, (int32_t)gnss.fix.hdop);      // x100
            uart_puts(&uart3, "  spd=");
            uart_put_x100(&uart3, gnss.fix.speed_x100);
            uart_puts(&uart3, " km/h");
            uart_puts(&uart3, "  cog=");
            uart_put_x100(&uart3, gnss.fix.cog_x100);
            uart_puts(&uart3, "  lat=");
            uart_put_int(&uart3, gnss.fix.lat);
            uart_puts(&uart3, "  lon=");
            uart_put_int(&uart3, gnss.fix.lon);
            uart_puts(&uart3, "  alt=");
            uart_put_int(&uart3, gnss.fix.alt_mm);
            uart_puts(&uart3, " mm  bad=");
            uart_put_int(&uart3, (int32_t)gnss.bad_count);
            uart_puts(&uart3, "\r\n");
        }

        // toggle LED every 1000 ms without blocking
        if ((ticks_ms - last_toggle) >= 1000)
        {
            GPIOB->ODR ^= (1<<0);
            last_toggle += 1000;
        }
    }
}