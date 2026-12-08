/**
 * @file test_view.c
 * @brief Unit tests for view.c (mapping port_t to AVR DDRx/PORTx/PINx registers).
 */
#include "avr/io.h"
#include "test_framework.h"
#include "view.h"

TEST_CASE(test_view_port_a_output_high_and_low) {
    avr_io_mock_reset();
    PORTA = 0x01U; /* Pre-existing bit 0 must remain undisturbed */

    port_t high = {.port = 'A', .position = 3, .dir = 1, .val = 1};
    ASSERT_EQ_INT(0, view_render_pin(&high));
    ASSERT_EQ_UINT(_BV(3), DDRA);
    ASSERT_EQ_UINT(0x01U | _BV(3), PORTA);

    port_t low = {.port = 'A', .position = 3, .dir = 1, .val = 0};
    ASSERT_EQ_INT(0, view_render_pin(&low));
    ASSERT_EQ_UINT(_BV(3), DDRA);
    ASSERT_EQ_UINT(0x01U, PORTA);
}

TEST_CASE(test_view_port_a_input_reads_pina) {
    avr_io_mock_reset();
    DDRA = 0xFFU;
    PINA = (uint8_t)_BV(4);

    port_t in_high = {.port = (char)(uint8_t)'A', .position = 4, .dir = 0, .val = 0};
    ASSERT_EQ_INT(0, view_render_pin(&in_high));
    ASSERT_EQ_U8((uint8_t)(0xFFU & ~_BV(4)), DDRA);
    ASSERT_EQ_U8(1U, in_high.val);

    port_t in_low = {.port = (char)(uint8_t)'A', .position = 2, .dir = 0, .val = 1};
    ASSERT_EQ_INT(0, view_render_pin(&in_low));
    ASSERT_EQ_U8(0U, in_low.val);
}

TEST_CASE(test_view_port_b_output_and_input) {
    avr_io_mock_reset();

    port_t out = {.port = (char)(uint8_t)'B', .position = 7, .dir = 1, .val = 1};
    ASSERT_EQ_INT(0, view_render_pin(&out));
    ASSERT_EQ_U8((uint8_t)_BV(7), DDRB);
    ASSERT_EQ_U8((uint8_t)_BV(7), PORTB);

    PINB = (uint8_t)_BV(2);
    port_t in = {.port = (char)(uint8_t)'B', .position = 2, .dir = 0, .val = 0};
    ASSERT_EQ_INT(0, view_render_pin(&in));
    ASSERT_EQ_U8(0U, DDRB & _BV(2));
    ASSERT_EQ_U8(1U, in.val);
}

TEST_CASE(test_view_port_d_allows_pins_2_through_7_only) {
    avr_io_mock_reset();

    /* Pins 0 and 1 are reserved for USART */
    port_t d0 = {.port = 'D', .position = 0, .dir = 1, .val = 1};
    port_t d1 = {.port = 'D', .position = 1, .dir = 1, .val = 1};
    ASSERT_EQ_INT(-1, view_render_pin(&d0));
    ASSERT_EQ_INT(-1, view_render_pin(&d1));
    ASSERT_EQ_UINT(0U, DDRD);
    ASSERT_EQ_UINT(0U, PORTD);

    /* Pin 2 and pin 7 are valid */
    port_t d2 = {.port = 'D', .position = 2, .dir = 1, .val = 1};
    port_t d7 = {.port = 'D', .position = 7, .dir = 1, .val = 1};
    ASSERT_EQ_INT(0, view_render_pin(&d2));
    ASSERT_EQ_INT(0, view_render_pin(&d7));
    ASSERT_EQ_UINT(_BV(2) | _BV(7), DDRD);
    ASSERT_EQ_UINT(_BV(2) | _BV(7), PORTD);
}

TEST_CASE(test_view_rejects_invalid_ports_and_positions) {
    avr_io_mock_reset();

    port_t port_c = {.port = (char)(uint8_t)'C', .position = 0, .dir = 1, .val = 1};
    port_t port_e = {.port = (char)(uint8_t)'E', .position = 0, .dir = 1, .val = 1};
    port_t bad_pos_a = {.port = (char)(uint8_t)'A', .position = 8, .dir = 1, .val = 1};
    port_t bad_pos_b = {.port = (char)(uint8_t)'B', .position = 8, .dir = 1, .val = 1};
    port_t bad_pos_d = {.port = (char)(uint8_t)'D', .position = 8, .dir = 1, .val = 1};
    port_t neg_pos_a = {.port = (char)(uint8_t)'A', .position = (char)(uint8_t)-1, .dir = 1, .val = 1};

    ASSERT_EQ_INT(-1, view_render_pin(NULL));
    ASSERT_EQ_INT(-1, view_render_pin(&port_c));
    ASSERT_EQ_INT(-1, view_render_pin(&port_e));
    ASSERT_EQ_INT(-1, view_render_pin(&bad_pos_a));
    ASSERT_EQ_INT(-1, view_render_pin(&bad_pos_b));
    ASSERT_EQ_INT(-1, view_render_pin(&bad_pos_d));
    ASSERT_EQ_INT(-1, view_render_pin(&neg_pos_a));
    ASSERT_EQ_UINT(0U, DDRA);
    ASSERT_EQ_UINT(0U, PORTA);
}

TEST_CASE(test_view_multi_bit_val_only_modifies_target_pin) {
    avr_io_mock_reset();

    port_t wide = {.port = 'A', .position = 2, .dir = 1, .val = 0x0F};
    ASSERT_EQ_INT(0, view_render_pin(&wide));
    ASSERT_EQ_UINT(_BV(2), DDRA);
    ASSERT_EQ_UINT(_BV(2), PORTA);
}

int main(void) {
    RUN_TEST(test_view_port_a_output_high_and_low);
    RUN_TEST(test_view_port_a_input_reads_pina);
    RUN_TEST(test_view_port_b_output_and_input);
    RUN_TEST(test_view_port_d_allows_pins_2_through_7_only);
    RUN_TEST(test_view_rejects_invalid_ports_and_positions);
    RUN_TEST(test_view_multi_bit_val_only_modifies_target_pin);
    TEST_SUMMARY("test_view");
}
