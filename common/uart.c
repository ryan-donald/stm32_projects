#include <stdarg.h>
#include <stdio.h>
#include "uart.h"

void uart_init(uart_t *uart, uint32_t baud)
{
    USART_TypeDef *registers = uart->config->uart_registers;

    // disable USART to configure
    registers->CR1 = 0;
    // 1 stop bit
    registers->CR2 = 0;
    // no flow control
    registers->CR3 = 0;
    // no prescaler
    registers->PRESC = 0;
    // sets baud rate
    registers->BRR = uart->config->ker_clk / baud;

    // enables USART with configuration
    registers->CR1 = USART_CR1_TE | USART_CR1_RE | USART_CR1_RXNEIE | USART_CR1_UE;

    // wait until the transmitter and receiver report they are enabled
    while ((registers->ISR & (USART_ISR_TEACK | USART_ISR_REACK))
           != (USART_ISR_TEACK | USART_ISR_REACK)) { };

    // enable the UART interrupt
    NVIC_EnableIRQ(uart->config->irq);
}

// queues len bytes for transmit, waits only while the tx ring buffer is full
void uart_write(uart_t *uart, const uint8_t *data, uint32_t len)
{
    uint32_t i = 0;

    while (i < len)
    {
        uint32_t head = uart->tx_head;

        // copy until the data ends or the buffer is full
        while (i < len)
        {
            uint32_t next = (head + 1) & (TX_BUF_SIZE - 1);
            if (next == uart->tx_tail)
            {
                break;
            }
            uart->config->tx_buf[head] = data[i++];
            head = next;
        }

        // publish the copied bytes and set interrupt enable bit to start sending
        uart->tx_head = head;
        uart->config->uart_registers->CR1 |= USART_CR1_TXEIE_TXFNFIE;

        // wait until there is space in the buffer if full
        while (i < len && ((uart->tx_head + 1) & (TX_BUF_SIZE - 1)) == uart->tx_tail) { };
    }
}

// formats a string into a stack buffer and queues it for transmit
void uart_printf(uart_t *uart, const char *fmt, ...)
{
    char buf[UART_PRINTF_BUF_SIZE];
    va_list args;

    va_start(args, fmt);
    int len = vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);

    if (len <= 0)
    {
        return;
    }
    if ((uint32_t)len >= sizeof(buf))
    {
        len = (int)(sizeof(buf) - 1);
    }

    uart_write(uart, (const uint8_t *)buf, (uint32_t)len);
}

// stores incoming data in the rx ring buffer and sends from the tx ring buffer
void uart_irq(uart_t *uart)
{
    USART_TypeDef *registers = uart->config->uart_registers;

    // clear overrun, will deadlock if we dont
    if (registers->ISR & USART_ISR_ORE)
    {
        registers->ICR = USART_ICR_ORECF;
    }

    // read rx data and store in ring buffer if not full.
    if (registers->ISR & USART_ISR_RXNE_RXFNE)
    {
        char c = (char)registers->RDR;
        uint32_t next = (uart->rx_head + 1) & (RX_BUF_SIZE - 1);

        if (next != uart->rx_tail)
        {
            uart->config->rx_buf[uart->rx_head] = c;
            uart->rx_head = next;
        }
    }

    // send next char and disable interrupt when empty
    if ((registers->CR1 & USART_CR1_TXEIE_TXFNFIE) && (registers->ISR & USART_ISR_TXE_TXFNF))
    {
        if (uart->tx_tail != uart->tx_head)
        {
            registers->TDR = uart->config->tx_buf[uart->tx_tail];
            uart->tx_tail = (uart->tx_tail + 1) & (TX_BUF_SIZE - 1);
        }

        if (uart->tx_tail == uart->tx_head)
        {
            registers->CR1 &= ~USART_CR1_TXEIE_TXFNFIE;
        }
    }
}

// waits until a character is in the rx ring buffer and returns it
char uart_getc(uart_t *uart)
{
    while (!uart_rx_ready(uart)) { };
    char c = uart->config->rx_buf[uart->rx_tail];
    uart->rx_tail = (uart->rx_tail + 1) & (RX_BUF_SIZE - 1);
    return c;
}

// returns true if the buffer is not empty.
bool uart_rx_ready(uart_t *uart)
{
    return uart->rx_head != uart->rx_tail;
}
