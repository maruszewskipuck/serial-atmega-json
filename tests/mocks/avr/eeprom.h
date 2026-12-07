/**
 * @file avr/eeprom.h
 * @brief Host-side in-memory mock for <avr/eeprom.h>.
 */
#ifndef TEST_MOCK_AVR_EEPROM_H
#define TEST_MOCK_AVR_EEPROM_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#ifndef EEMEM
#define EEMEM
#endif

void eeprom_read_block(void *__dst, const void *__src, size_t __n);
void eeprom_update_block(const void *__src, void *__dst, size_t __n);

/* Test inspection & control helpers */
extern size_t avr_eeprom_read_count;
extern size_t avr_eeprom_write_count;
extern int avr_eeprom_simulate_erased;

void avr_eeprom_mock_reset(void);

#ifdef __cplusplus
}
#endif

#endif /* TEST_MOCK_AVR_EEPROM_H */
