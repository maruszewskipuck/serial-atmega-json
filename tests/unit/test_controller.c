/**
 * @file test_controller.c
 * @brief Unit & regression tests for controller.c (JSON framing, JSMN parsing, validation, and processing).
 */
#include "avr/eeprom.h"
#include "controller.h"
#include "model.h"
#include "test_framework.h"
#include "usart_mock.h"

static int observer_calls = 0;
static port_t observed_pin;

static int test_observer(port_t *pin) {
    observer_calls++;
    if (pin) {
        observed_pin = *pin;
    }
    return 0;
}

static void push_string(json_t *j, const char *s) {
    while (*s) {
        json_push_char(j, *s++);
    }
}

static void setup_controller(controller_t *cr) {
    avr_eeprom_mock_reset();
    avr_eeprom_simulate_erased = 1;
    usart_mock_reset();
    observer_calls = 0;
    memset(&observed_pin, 0, sizeof(observed_pin));
    memset(cr, 0, sizeof(*cr));
    model_init(test_observer);
    observer_calls = 0;
    json_init(&cr->json);
}

TEST_CASE(test_json_init_and_clear_reset_state) {
    json_t j;
    json_init(&j);

    ASSERT_TRUE(j.end_ptr == j.str);
    ASSERT_EQ_INT(0, j.counter);
    ASSERT_EQ_INT(0, j.has_body);
    ASSERT_EQ_INT(0, json_ready(&j));

    push_string(&j, "{\"port\":\"A\"}");
    ASSERT_EQ_INT(1, json_ready(&j));

    ASSERT_EQ_INT(0, json_clear(&j));
    ASSERT_TRUE(j.end_ptr == j.str);
    ASSERT_EQ_INT(0, j.counter);
    ASSERT_EQ_INT(0, j.has_body);
    ASSERT_EQ_INT(0, json_ready(&j));
    ASSERT_STR_EQ("", j.str);
}

TEST_CASE(test_json_push_char_tracks_brace_balance) {
    json_t j;
    json_init(&j);

    ASSERT_EQ_INT(0, json_push_char(&j, ' '));
    ASSERT_EQ_INT(0, json_ready(&j));

    ASSERT_EQ_INT(0, json_push_char(&j, '{'));
    ASSERT_EQ_INT(1, j.has_body);
    ASSERT_EQ_INT(1, j.counter);
    ASSERT_EQ_INT(0, json_ready(&j));

    ASSERT_EQ_INT(0, json_push_char(&j, '{'));
    ASSERT_EQ_INT(2, j.counter);
    ASSERT_EQ_INT(0, json_ready(&j));

    ASSERT_EQ_INT(0, json_push_char(&j, '}'));
    ASSERT_EQ_INT(1, j.counter);
    ASSERT_EQ_INT(0, json_ready(&j));

    ASSERT_EQ_INT(0, json_push_char(&j, '}'));
    ASSERT_EQ_INT(0, j.counter);
    ASSERT_EQ_INT(1, json_ready(&j));
}

/* Regression test: pushing up to JSON_SIZE-1 chars must stay in bounds and
 * pushing the JSON_SIZE-th char must report overflow without corrupting end_ptr. */
TEST_CASE(test_json_push_char_exact_capacity_and_overflow_protection) {
    usart_mock_reset();
    json_t j;
    json_init(&j);

    for (int i = 0; i < JSON_SIZE - 1; i++) {
        ASSERT_EQ_INT(0, json_push_char(&j, 'a'));
    }

    ASSERT_TRUE(j.end_ptr == j.str + JSON_SIZE - 1);
    ASSERT_EQ_CHAR('\0', j.str[JSON_SIZE - 1]);
    ASSERT_STR_EQ("", usart_mock_output());

    /* One more byte exceeds usable capacity (must leave room for '\0') */
    ASSERT_EQ_INT(1, json_push_char(&j, 'b'));
    ASSERT_STR_CONTAINS(usart_mock_output(), "e: data too long");
    ASSERT_TRUE(j.end_ptr == j.str);
    ASSERT_EQ_INT(0, j.counter);
    ASSERT_EQ_INT(0, j.has_body);
    ASSERT_STR_EQ("", j.str);

    /* Buffer remains usable after overflow recovery */
    ASSERT_EQ_INT(0, json_push_char(&j, '{'));
    ASSERT_EQ_INT(0, json_push_char(&j, '}'));
    ASSERT_EQ_INT(1, json_ready(&j));
}

/* Regression test: zero-initialized json_t (end_ptr == NULL) auto-initializes safely. */
TEST_CASE(test_json_push_char_handles_zero_initialized_struct) {
    controller_t cr = {0};

    ASSERT_TRUE(cr.json.end_ptr == NULL);
    ASSERT_EQ_INT(0, json_push_char(&cr.json, '{'));
    ASSERT_EQ_INT(0, json_push_char(&cr.json, '}'));
    ASSERT_TRUE(cr.json.end_ptr == cr.json.str + 2);
    ASSERT_EQ_INT(1, json_ready(&cr.json));
    ASSERT_STR_EQ("{}", cr.json.str);
}

/* Regression test: valid payload must update model and NOT print "e:process". */
TEST_CASE(test_controller_process_valid_payload_updates_model_without_error) {
    controller_t cr;
    setup_controller(&cr);

    push_string(&cr.json, "{\"port\":\"B\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"4\"}");
    ASSERT_EQ_INT(1, json_ready(&cr.json));

    controller_process(&cr);

    ASSERT_EQ_INT(1, observer_calls);
    ASSERT_EQ_CHAR('B', observed_pin.port);
    ASSERT_EQ_CHAR(4, observed_pin.position);
    ASSERT_EQ_CHAR(1, observed_pin.dir);
    ASSERT_EQ_CHAR(1, observed_pin.val);

    port_t stored = {0};
    ASSERT_EQ_CHAR(0, model_get_pin('B', 4, &stored));
    ASSERT_EQ_CHAR(1, stored.dir);
    ASSERT_EQ_CHAR(1, stored.val);

    ASSERT_STR_CONTAINS(usart_mock_output(), "JSMN dziala!!!");
    ASSERT_STR_NOT_CONTAINS(usart_mock_output(), "e:process");

    /* Buffer is cleared after processing */
    ASSERT_EQ_INT(0, json_ready(&cr.json));
    ASSERT_TRUE(cr.json.end_ptr == cr.json.str);
}

/* Regression test: parse failure must NOT call model_update_pin or print "e:process". */
TEST_CASE(test_controller_process_parse_error_skips_model_update) {
    controller_t cr;
    setup_controller(&cr);

    /* Unterminated string triggers JSMN_ERROR_PART even in non-strict JSMN */
    push_string(&cr.json, "{\"port\":\"unterminated}");
    controller_process(&cr);

    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), "Failed to parse JSON:");
    ASSERT_STR_NOT_CONTAINS(usart_mock_output(), "e:process");
    ASSERT_EQ_INT(0, json_ready(&cr.json));
}

/* Regression test: valid JSON with a port rejected by model_update_pin prints "e:process". */
TEST_CASE(test_controller_process_reports_model_update_failure) {
    controller_t cr;
    setup_controller(&cr);

    push_string(&cr.json, "{\"port\":\"Z\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"0\"}");
    controller_process(&cr);

    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), "\"e:process\"");
    ASSERT_EQ_INT(0, json_ready(&cr.json));
}

TEST_CASE(test_controller_process_validates_field_lengths_and_ranges) {
    controller_t cr;

    /* Invalid port length */
    setup_controller(&cr);
    push_string(&cr.json, "{\"port\":\"AB\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"0\"}");
    controller_process(&cr);
    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), "port.badlen");
    ASSERT_STR_NOT_CONTAINS(usart_mock_output(), "e:process");

    /* Invalid dir value */
    setup_controller(&cr);
    push_string(&cr.json, "{\"port\":\"A\",\"dir\":\"2\",\"val\":\"1\",\"pos\":\"0\"}");
    controller_process(&cr);
    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), "dir.not0-1");
    ASSERT_STR_NOT_CONTAINS(usart_mock_output(), "e:process");

    /* Invalid val value */
    setup_controller(&cr);
    push_string(&cr.json, "{\"port\":\"A\",\"dir\":\"1\",\"val\":\"5\",\"pos\":\"0\"}");
    controller_process(&cr);
    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), "val.not0-1");
    ASSERT_STR_NOT_CONTAINS(usart_mock_output(), "e:process");

    /* Invalid pos range (8 is out of 0..7) */
    setup_controller(&cr);
    push_string(&cr.json, "{\"port\":\"A\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"8\"}");
    controller_process(&cr);
    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), "pos.not0-7");
    ASSERT_STR_NOT_CONTAINS(usart_mock_output(), "e:process");

    /* Invalid pos length */
    setup_controller(&cr);
    push_string(&cr.json, "{\"port\":\"A\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"10\"}");
    controller_process(&cr);
    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), "pos.badlen");
    ASSERT_STR_NOT_CONTAINS(usart_mock_output(), "e:process");
}

/* Regression test: extern json_t json declared in controller.h links cleanly under -fno-common. */
TEST_CASE(test_controller_extern_json_singleton_links) {
    json_init(&json);
    ASSERT_TRUE(json.end_ptr == json.str);
    ASSERT_EQ_INT(0, json_ready(&json));
}

int main(void) {
    RUN_TEST(test_json_init_and_clear_reset_state);
    RUN_TEST(test_json_push_char_tracks_brace_balance);
    RUN_TEST(test_json_push_char_exact_capacity_and_overflow_protection);
    RUN_TEST(test_json_push_char_handles_zero_initialized_struct);
    RUN_TEST(test_controller_process_valid_payload_updates_model_without_error);
    RUN_TEST(test_controller_process_parse_error_skips_model_update);
    RUN_TEST(test_controller_process_reports_model_update_failure);
    RUN_TEST(test_controller_process_validates_field_lengths_and_ranges);
    RUN_TEST(test_controller_extern_json_singleton_links);
    TEST_SUMMARY("test_controller");
}
