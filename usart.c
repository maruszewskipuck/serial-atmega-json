/**
 * @file usart.c
 * @brief Implementacja funkcji transmisji i diagnostyki przez interfejs szeregowy USART.
 */
#include <avr/io.h>
#include "usart.h"

void transmit_char(char data) {
    while (!(UCSRA & _BV(UDRE))); // czekaj, az UDR bedzie pusty
    UDR = data;
}

void transmit_cstr(const char *str) {
    while (*str) {
        transmit_char(*str);
        str++;
    }
}

void println(const char *str) {
    transmit_cstr(str);
    transmit_cstr("\r\n");
}
