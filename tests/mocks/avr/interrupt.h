/**
 * @file avr/interrupt.h
 * @brief Host-side stub for <avr/interrupt.h> (for tests & static analysis).
 */
#ifndef TEST_MOCK_AVR_INTERRUPT_H
#define TEST_MOCK_AVR_INTERRUPT_H

#ifndef cli
#define cli() ((void)0)
#endif

#ifndef sei
#define sei() ((void)0)
#endif

#ifndef ISR
#define ISR(vector) void vector(void)
#endif

#endif /* TEST_MOCK_AVR_INTERRUPT_H */
