/**
 * @file usart_mock.c
 * @brief Implementation of the capturing USART mock.
 */
#include <string.h>
#include "usart.h"
#include "usart_mock.h"

static char mock_tx_buf[USART_MOCK_BUF_SIZE];
static size_t mock_tx_len = 0;
static size_t mock_println_calls = 0;

void usart_mock_reset(void) {
    memset(mock_tx_buf, 0, sizeof(mock_tx_buf));
    mock_tx_len = 0;
    mock_println_calls = 0;
}

const char *usart_mock_output(void) {
    return mock_tx_buf;
}

size_t usart_mock_output_len(void) {
    return mock_tx_len;
}

size_t usart_mock_println_count(void) {
    return mock_println_calls;
}

void transmit_char(char data) {
    if (mock_tx_len + 1 < USART_MOCK_BUF_SIZE) {
        mock_tx_buf[mock_tx_len++] = data;
        mock_tx_buf[mock_tx_len] = '\0';
    }
}

void transmit_cstr(const char *str) {
    if (!str) {
        return;
    }
    while (*str) {
        transmit_char(*str++);
    }
}

void println(const char *str) {
    mock_println_calls++;
    transmit_cstr(str);
    transmit_cstr("\r\n");
}
