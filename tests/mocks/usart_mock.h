/**
 * @file usart_mock.h
 * @brief Capturing mock for usart.h functions used in controller/integration tests.
 */
#ifndef TEST_USART_MOCK_H
#define TEST_USART_MOCK_H

#include <stddef.h>

#ifdef __cplusplus
extern "C" {
#endif

#define USART_MOCK_BUF_SIZE 1024

void usart_mock_reset(void);
const char *usart_mock_output(void);
size_t usart_mock_output_len(void);
size_t usart_mock_println_count(void);

#ifdef __cplusplus
}
#endif

#endif /* TEST_USART_MOCK_H */
