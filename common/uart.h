#ifndef UART_H
#define UART_H

#include <stdbool.h>
#include <stdint.h>
#include "bsp.h"

#define RX_BUF_SIZE          256        // UART receive buffer, must be a power of 2
#define TX_BUF_SIZE          512        // UART transmit buffer, must be a power of 2
#define UART_PRINTF_BUF_SIZE 256        // max formatted line length for uart_printf [bytes]

// fixed per port
typedef struct
{
    USART_TypeDef *uart_registers;
    IRQn_Type irq;
    uint32_t ker_clk;                   // kernel clock feeding the baud generator [Hz]

    volatile uint8_t *rx_buf;           // RX_BUF_SIZE bytes
    volatile uint8_t *tx_buf;           // TX_BUF_SIZE bytes
} uart_config_t;

// runtime state of one port
typedef struct
{
    const uart_config_t *config;

    volatile uint32_t rx_head, rx_tail;
    volatile uint32_t tx_head, tx_tail;
} uart_t;


void uart_init(uart_t *uart, uint32_t baud);
void uart_irq(uart_t *uart);
void uart_write(uart_t *uart, const uint8_t *data, uint32_t len);
void uart_printf(uart_t *uart, const char *fmt, ...) __attribute__((format(printf, 2, 3)));
char uart_getc(uart_t *uart);
bool uart_rx_ready(uart_t *uart);

#endif
