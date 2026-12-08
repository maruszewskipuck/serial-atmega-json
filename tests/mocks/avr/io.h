/**
 * @file avr/io.h
 * @brief Host-side fake ATmega16A I/O and USART registers for unit testing.
 */
#ifndef TEST_MOCK_AVR_IO_H
#define TEST_MOCK_AVR_IO_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef _BV
#define _BV(bit) (1U << (bit))
#endif

/* ATmega16A USART bit positions */
#define UDRE  5
#define RXEN  4
#define TXEN  3
#define RXCIE 7
#define TXCIE 6
#define URSEL 7
#define UCSZ0 1
#define UCSZ1 2

/* Fake GPIO registers */
extern volatile uint8_t DDRA;
extern volatile uint8_t PORTA;
extern volatile uint8_t PINA;

extern volatile uint8_t DDRB;
extern volatile uint8_t PORTB;
extern volatile uint8_t PINB;

extern volatile uint8_t DDRC;
extern volatile uint8_t PORTC;
extern volatile uint8_t PINC;

extern volatile uint8_t DDRD;
extern volatile uint8_t PORTD;
extern volatile uint8_t PIND;

/* Fake USART registers */
extern volatile uint8_t UCSRA;
extern volatile uint8_t UCSRB;
extern volatile uint8_t UCSRC;
extern volatile uint8_t UDR;
extern volatile uint8_t UBRRL;
extern volatile uint8_t UBRRH;

/* Fake status register */
extern volatile uint8_t SREG;

/** Reset all fake AVR registers to power-on defaults (0). */
void avr_io_mock_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* TEST_MOCK_AVR_IO_H */
