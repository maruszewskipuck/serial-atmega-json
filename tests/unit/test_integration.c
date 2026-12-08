/**
 * @file test_integration.c
 * @brief End-to-end MVC integration tests: JSON stream -> controller -> model -> view -> AVR registers.
 */
#include "avr/eeprom.h"
#include "avr/io.h"
#include "controller.h"
#include "model.h"
#include "test_framework.h"
#include "usart_mock.h"
#include "view.h"

static void feed_json(controller_t *cr, const char *payload) {
    const uint8_t *p = (const uint8_t *)payload;
    while (*p != 0U) {
        json_push_char(&cr->json, (char)*p++);
    }
    if (json_ready(&cr->json)) {
        controller_process(cr);
    }
}

static void setup_system(controller_t *cr) {
    avr_io_mock_reset();
    avr_eeprom_mock_reset();
    avr_eeprom_simulate_erased = 1;
    usart_mock_reset();
    memset(cr, 0, sizeof(*cr));
    model_init(view_render_pin);
    json_init(&cr->json);
}

TEST_CASE(test_mvc_json_command_sets_and_clears_port_a_pin) {
    controller_t cr;
    setup_system(&cr);

    feed_json(&cr, "{\"port\":\"A\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"2\"}");
    ASSERT_EQ_UINT(_BV(2), DDRA);
    ASSERT_EQ_UINT(_BV(2), PORTA);

    feed_json(&cr, "{\"port\":\"A\",\"dir\":\"1\",\"val\":\"0\",\"pos\":\"2\"}");
    ASSERT_EQ_UINT(_BV(2), DDRA);
    ASSERT_EQ_UINT(0U, PORTA);
}

TEST_CASE(test_mvc_multiple_sequential_json_commands) {
    controller_t cr;
    setup_system(&cr);

    feed_json(&cr, "{\"port\":\"A\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"0\"}");
    feed_json(&cr, "{\"port\":\"B\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"5\"}");
    feed_json(&cr, "{\"port\":\"D\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"6\"}");

    ASSERT_EQ_UINT(_BV(0), DDRA);
    ASSERT_EQ_UINT(_BV(0), PORTA);
    ASSERT_EQ_UINT(_BV(5), DDRB);
    ASSERT_EQ_UINT(_BV(5), PORTB);
    ASSERT_EQ_UINT(_BV(6), DDRD);
    ASSERT_EQ_UINT(_BV(6), PORTD);
}

TEST_CASE(test_mvc_reserved_port_d_uart_pins_not_modified) {
    controller_t cr;
    setup_system(&cr);

    feed_json(&cr, "{\"port\":\"D\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"0\"}");
    feed_json(&cr, "{\"port\":\"D\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"1\"}");

    ASSERT_EQ_UINT(0U, DDRD);
    ASSERT_EQ_UINT(0U, PORTD);
}

int main(void) {
    RUN_TEST(test_mvc_json_command_sets_and_clears_port_a_pin);
    RUN_TEST(test_mvc_multiple_sequential_json_commands);
    RUN_TEST(test_mvc_reserved_port_d_uart_pins_not_modified);
    TEST_SUMMARY("test_integration");
}
