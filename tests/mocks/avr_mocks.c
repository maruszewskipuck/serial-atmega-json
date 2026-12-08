/**
 * @file avr_mocks.c
 * @brief Implementation of fake AVR registers and in-memory EEPROM mock.
 */
#include <string.h>
#include "avr/io.h"
#include "avr/eeprom.h"

volatile uint8_t DDRA = 0;
volatile uint8_t PORTA = 0;
volatile uint8_t PINA = 0;

volatile uint8_t DDRB = 0;
volatile uint8_t PORTB = 0;
volatile uint8_t PINB = 0;

volatile uint8_t DDRC = 0;
volatile uint8_t PORTC = 0;
volatile uint8_t PINC = 0;

volatile uint8_t DDRD = 0;
volatile uint8_t PORTD = 0;
volatile uint8_t PIND = 0;

volatile uint8_t UCSRA = 0;
volatile uint8_t UCSRB = 0;
volatile uint8_t UCSRC = 0;
volatile uint8_t UDR = 0;
volatile uint8_t UBRRL = 0;
volatile uint8_t UBRRH = 0;
volatile uint8_t SREG = 0;

size_t avr_eeprom_read_count = 0;
size_t avr_eeprom_write_count = 0;
int avr_eeprom_simulate_erased = 0;

void avr_io_mock_reset(void) {
    DDRA = 0;
    PORTA = 0;
    PINA = 0;
    DDRB = 0;
    PORTB = 0;
    PINB = 0;
    DDRC = 0;
    PORTC = 0;
    PINC = 0;
    DDRD = 0;
    PORTD = 0;
    PIND = 0;
    UCSRA = 0;
    UCSRB = 0;
    UCSRC = 0;
    UDR = 0;
    UBRRL = 0;
    UBRRH = 0;
    SREG = 0;
}

void avr_eeprom_mock_reset(void) {
    avr_eeprom_read_count = 0;
    avr_eeprom_write_count = 0;
    avr_eeprom_simulate_erased = 0;
}

void eeprom_read_block(void *__dst, const void *__src, size_t __n) {
    avr_eeprom_read_count++;
    if (avr_eeprom_simulate_erased) {
        memset(__dst, 0xFF, __n);
    } else {
        memcpy(__dst, __src, __n);
    }
}

void eeprom_update_block(const void *__src, void *__dst, size_t __n) {
    avr_eeprom_write_count++;
    memcpy(__dst, __src, __n);
}
