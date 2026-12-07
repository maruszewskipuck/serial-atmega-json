/**
 * @file test_usart.c
 * @brief Unit tests for usart.c (AVR USART register transmission routines).
 */
#include "avr/io.h"
#include "test_framework.h"
#include "usart.h"

TEST_CASE(test_transmit_char_writes_udr_when_udre_ready) {
    avr_io_mock_reset();
    UCSRA = (uint8_t)_BV(UDRE);

    transmit_char('Z');
    ASSERT_EQ_UINT((uint8_t)'Z', UDR);
}

TEST_CASE(test_transmit_cstr_handles_empty_and_non_empty_strings) {
    avr_io_mock_reset();
    UCSRA = (uint8_t)_BV(UDRE);
    UDR = 0xAAU;

    transmit_cstr("");
    ASSERT_EQ_UINT(0xAAU, UDR);

    transmit_cstr("OK");
    ASSERT_EQ_UINT((uint8_t)'K', UDR);
}

TEST_CASE(test_println_terminates_with_crlf) {
    avr_io_mock_reset();
    UCSRA = (uint8_t)_BV(UDRE);

    println("hello");
    ASSERT_EQ_UINT((uint8_t)'\n', UDR);
}

int main(void) {
    RUN_TEST(test_transmit_char_writes_udr_when_udre_ready);
    RUN_TEST(test_transmit_cstr_handles_empty_and_non_empty_strings);
    RUN_TEST(test_println_terminates_with_crlf);
    TEST_SUMMARY("test_usart");
}
