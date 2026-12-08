/**
 * @file usart.c
 * @brief Implementacja funkcji transmisji i diagnostyki przez interfejs szeregowy USART.
 */
#include <stddef.h>
#include <avr/io.h>
#include "usart.h"

void transmit_char(char data) {
    while (!(UCSRA & _BV(UDRE))); // czekaj, aż UDR będzie pusty
    UDR = data;
}

void transmit_cstr(const char *str) {
    if (str == NULL) {
        return;
    }
    while (*str) {
        transmit_char(*str);
        str++;
    }
}

void println(const char *str) {
    if (str == NULL) {
        return;
    }
    transmit_cstr(str);
    transmit_cstr("\r\n");
}
