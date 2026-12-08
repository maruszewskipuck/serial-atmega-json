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

static int push_byte(json_t *j, uint8_t b) {
    return json_push_char(j, (char)b);
}

static void push_string(json_t *j, const char *s) {
    const uint8_t *p = (const uint8_t *)s;
    while (*p != 0U) {
        push_byte(j, *p++);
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
    ASSERT_EQ_U8(0U, j.counter);
    ASSERT_EQ_U8(0U, j.has_body);
    ASSERT_EQ_INT(0, json_ready(&j));

    push_string(&j, "{\"port\":\"A\"}");
    ASSERT_EQ_INT(1, json_ready(&j));

    ASSERT_EQ_INT(0, json_clear(&j));
    ASSERT_TRUE(j.end_ptr == j.str);
    ASSERT_EQ_U8(0U, j.counter);
    ASSERT_EQ_U8(0U, j.has_body);
    ASSERT_EQ_INT(0, json_ready(&j));
    ASSERT_STR_EQ("", j.str);
}

TEST_CASE(test_json_push_char_tracks_brace_balance) {
    json_t j;
    json_init(&j);

    ASSERT_EQ_INT(0, push_byte(&j, (uint8_t)' '));
    ASSERT_EQ_INT(0, json_ready(&j));

    ASSERT_EQ_INT(0, push_byte(&j, (uint8_t)'{'));
    ASSERT_EQ_U8(1U, j.has_body);
    ASSERT_EQ_U8(1U, j.counter);
    ASSERT_EQ_INT(0, json_ready(&j));

    ASSERT_EQ_INT(0, push_byte(&j, (uint8_t)'{'));
    ASSERT_EQ_U8(2U, j.counter);
    ASSERT_EQ_INT(0, json_ready(&j));

    ASSERT_EQ_INT(0, push_byte(&j, (uint8_t)'}'));
    ASSERT_EQ_U8(1U, j.counter);
    ASSERT_EQ_INT(0, json_ready(&j));

    ASSERT_EQ_INT(0, push_byte(&j, (uint8_t)'}'));
    ASSERT_EQ_U8(0U, j.counter);
    ASSERT_EQ_INT(1, json_ready(&j));
}

/* Regression test: pushing up to JSON_SIZE-1 chars must stay in bounds and
 * pushing the JSON_SIZE-th char must report overflow without corrupting end_ptr. */
TEST_CASE(test_json_push_char_exact_capacity_and_overflow_protection) {
    usart_mock_reset();
    json_t j;
    json_init(&j);

    for (int i = 0; i < JSON_SIZE - 1; i++) {
        ASSERT_EQ_INT(0, push_byte(&j, (uint8_t)'a'));
    }

    ASSERT_TRUE(j.end_ptr == j.str + JSON_SIZE - 1);
    ASSERT_EQ_U8((uint8_t)'\0', j.str[JSON_SIZE - 1]);
    ASSERT_STR_EQ("", usart_mock_output());

    /* One more byte exceeds usable capacity (must leave room for '\0') */
    ASSERT_EQ_INT(1, push_byte(&j, (uint8_t)'b'));
    ASSERT_STR_CONTAINS(usart_mock_output(), LOG_ERR_TOO_LONG);
    ASSERT_TRUE(j.end_ptr == j.str);
    ASSERT_EQ_U8(0U, j.counter);
    ASSERT_EQ_U8(0U, j.has_body);
    ASSERT_STR_EQ("", j.str);

    /* Buffer remains usable after overflow recovery */
    ASSERT_EQ_INT(0, push_byte(&j, (uint8_t)'{'));
    ASSERT_EQ_INT(0, push_byte(&j, (uint8_t)'}'));
    ASSERT_EQ_INT(1, json_ready(&j));
}

/* Regression test: zero-initialized json_t (end_ptr == NULL) auto-initializes safely. */
TEST_CASE(test_json_push_char_handles_zero_initialized_struct) {
    controller_t cr = {0};

    ASSERT_TRUE(cr.json.end_ptr == NULL);
    ASSERT_EQ_INT(0, push_byte(&cr.json, (uint8_t)'{'));
    ASSERT_EQ_INT(0, push_byte(&cr.json, (uint8_t)'}'));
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
    ASSERT_EQ_U8((uint8_t)'B', observed_pin.port);
    ASSERT_EQ_U8(4U, observed_pin.position);
    ASSERT_EQ_U8(1U, observed_pin.dir);
    ASSERT_EQ_U8(1U, observed_pin.val);

    port_t stored = {0};
    ASSERT_EQ_U8(0U, model_get_pin((char)(uint8_t)'B', (char)(uint8_t)4U, &stored));
    ASSERT_EQ_U8(1U, stored.dir);
    ASSERT_EQ_U8(1U, stored.val);

    ASSERT_STR_CONTAINS(usart_mock_output(), LOG_OK);
    ASSERT_STR_NOT_CONTAINS(usart_mock_output(), LOG_ERR_PROCESS);

    /* Buffer is cleared after processing */
    ASSERT_EQ_INT(0, json_ready(&cr.json));
    ASSERT_TRUE(cr.json.end_ptr == cr.json.str);
}

/* Regression test: parse failure must NOT call model_update_pin or print "!E". */
TEST_CASE(test_controller_process_parse_error_skips_model_update) {
    controller_t cr;
    setup_controller(&cr);

    /* Unterminated string triggers JSMN_ERROR_PART even in non-strict JSMN */
    push_string(&cr.json, "{\"port\":\"unterminated}");
    controller_process(&cr);

    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), LOG_ERR_JSON);
    ASSERT_STR_NOT_CONTAINS(usart_mock_output(), LOG_ERR_PROCESS);
    ASSERT_EQ_INT(0, json_ready(&cr.json));
}

/* Regression test: valid JSON with a port rejected by model_update_pin prints "!E". */
TEST_CASE(test_controller_process_reports_model_update_failure) {
    controller_t cr;
    setup_controller(&cr);

    push_string(&cr.json, "{\"port\":\"Z\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"0\"}");
    controller_process(&cr);

    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), LOG_ERR_PROCESS);
    ASSERT_EQ_INT(0, json_ready(&cr.json));
}

TEST_CASE(test_controller_process_validates_field_lengths_and_ranges) {
    controller_t cr;

    /* Invalid port length */
    setup_controller(&cr);
    push_string(&cr.json, "{\"port\":\"AB\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"0\"}");
    controller_process(&cr);
    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), LOG_ERR_PORT_LEN);
    ASSERT_STR_NOT_CONTAINS(usart_mock_output(), LOG_ERR_PROCESS);

    /* Invalid dir value */
    setup_controller(&cr);
    push_string(&cr.json, "{\"port\":\"A\",\"dir\":\"2\",\"val\":\"1\",\"pos\":\"0\"}");
    controller_process(&cr);
    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), LOG_ERR_DIR_RANGE);
    ASSERT_STR_NOT_CONTAINS(usart_mock_output(), LOG_ERR_PROCESS);

    /* Invalid val value */
    setup_controller(&cr);
    push_string(&cr.json, "{\"port\":\"A\",\"dir\":\"1\",\"val\":\"5\",\"pos\":\"0\"}");
    controller_process(&cr);
    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), LOG_ERR_VAL_RANGE);
    ASSERT_STR_NOT_CONTAINS(usart_mock_output(), LOG_ERR_PROCESS);

    /* Invalid pos range (8 is out of 0..7) */
    setup_controller(&cr);
    push_string(&cr.json, "{\"port\":\"A\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"8\"}");
    controller_process(&cr);
    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), LOG_ERR_POS_RANGE);
    ASSERT_STR_NOT_CONTAINS(usart_mock_output(), LOG_ERR_PROCESS);

    /* Invalid pos length */
    setup_controller(&cr);
    push_string(&cr.json, "{\"port\":\"A\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"10\"}");
    controller_process(&cr);
    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), LOG_ERR_POS_LEN);
    ASSERT_STR_NOT_CONTAINS(usart_mock_output(), LOG_ERR_PROCESS);
}

/* Regression test: extern json_t json declared in controller.h links cleanly under -fno-common. */
TEST_CASE(test_controller_extern_json_singleton_links) {
    json_init(&json);
    ASSERT_TRUE(json.end_ptr == json.str);
    ASSERT_EQ_INT(0, json_ready(&json));
}

/* Regression test: corrupted out-of-range end_ptr must never write outside json_t.str. */
TEST_CASE(test_json_push_char_recovers_from_out_of_range_end_ptr) {
    struct {
        uint8_t guard_before[16];
        json_t j;
        uint8_t guard_after[16];
    } box;

    memset(box.guard_before, 0xAA, sizeof(box.guard_before));
    memset(box.guard_after, 0xAA, sizeof(box.guard_after));
    json_init(&box.j);

    /* Pointer below json->str */
    box.j.end_ptr = box.j.str - 4;
    ASSERT_EQ_INT(0, push_byte(&box.j, (uint8_t)'{'));
    ASSERT_TRUE(box.j.end_ptr == box.j.str + 1);
    ASSERT_STR_EQ("{", box.j.str);

    /* Pointer past json->str + JSON_SIZE */
    box.j.end_ptr = box.j.str + JSON_SIZE + 4;
    ASSERT_EQ_INT(0, push_byte(&box.j, (uint8_t)'{'));
    ASSERT_TRUE(box.j.end_ptr == box.j.str + 1);
    ASSERT_STR_EQ("{", box.j.str);

    for (size_t i = 0; i < sizeof(box.guard_before); i++) {
        ASSERT_EQ_U8(0xAAU, box.guard_before[i]);
        ASSERT_EQ_U8(0xAAU, box.guard_after[i]);
    }
}

/* Regression test: stray '}' before '{' must not underflow counter into false readiness. */
TEST_CASE(test_json_push_char_prevents_brace_counter_underflow) {
    json_t j;
    json_init(&j);

    ASSERT_EQ_INT(0, push_byte(&j, (uint8_t)'}'));
    ASSERT_EQ_U8(0U, j.counter);
    ASSERT_EQ_U8(0U, j.has_body);
    ASSERT_EQ_INT(0, json_ready(&j));

    ASSERT_EQ_INT(0, push_byte(&j, (uint8_t)'{'));
    ASSERT_EQ_U8(1U, j.counter);
    ASSERT_EQ_U8(1U, j.has_body);
    ASSERT_EQ_INT(0, json_ready(&j));
}

/* Regression test: dangling key at end of token array (including exact JSON_MAX_TOKENS)
 * must not read cr->json.t[i+1] out of bounds. */
TEST_CASE(test_controller_process_rejects_dangling_key_without_oob) {
    controller_t cr;

    /* Dangling key as final token */
    setup_controller(&cr);
    push_string(&cr.json, "{\"port\"}");
    controller_process(&cr);
    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), LOG_ERR_PORT_LEN);

    /* Exact JSON_MAX_TOKENS (32): 1 object + 15 key/val pairs (30 tokens) + 1 dangling "port" */
    setup_controller(&cr);
    push_string(&cr.json,
                "{\"a\":1,\"b\":1,\"c\":1,\"d\":1,\"e\":1,\"f\":1,\"g\":1,\"h\":1,"
                "\"i\":1,\"j\":1,\"k\":1,\"l\":1,\"m\":1,\"n\":1,\"o\":1,\"port\"}");
    controller_process(&cr);
    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_STR_CONTAINS(usart_mock_output(), LOG_ERR_PORT_LEN);
}

/* Regression test: non-NUL-terminated str buffer must not cause unbounded strlen read. */
TEST_CASE(test_controller_process_handles_unterminated_buffer_safely) {
    controller_t cr;
    setup_controller(&cr);

    memset(cr.json.str, 'x', JSON_SIZE);
    controller_process(&cr);

    ASSERT_EQ_INT(0, observer_calls);
    ASSERT_TRUE(cr.json.end_ptr == cr.json.str);
    ASSERT_STR_EQ("", cr.json.str);
}

/* Regression test: NULL arguments to controller/json APIs fail safely without dereferencing. */
TEST_CASE(test_controller_null_pointer_guards) {
    json_init(NULL);
    ASSERT_EQ_INT(-1, json_clear(NULL));
    ASSERT_EQ_INT(0, json_ready(NULL));
    ASSERT_EQ_INT(1, push_byte(NULL, (uint8_t)'{'));
    controller_process(NULL);
}

/* Regression test: embedded NUL bytes must not pollute json->str or split JSON payload. */
TEST_CASE(test_json_push_char_ignores_embedded_nul_bytes) {
    controller_t cr;
    setup_controller(&cr);

    const uint8_t *payload = (const uint8_t *)"{\"port\":\"A\",\"dir\":\"1\",\"val\":\"1\",\"pos\":\"3\"}";
    size_t payload_len = strlen((const char *)payload);
    for (size_t i = 0; i < payload_len; i++) {
        ASSERT_EQ_INT(0, push_byte(&cr.json, payload[i]));
        ASSERT_EQ_INT(0, push_byte(&cr.json, 0U));
        ASSERT_EQ_INT(0, push_byte(&cr.json, 0U));
        ASSERT_EQ_INT(0, push_byte(&cr.json, 0U));
    }

    for (size_t i = 0; i <= payload_len; i++) {
        ASSERT_EQ_U8(payload[i], cr.json.str[i]);
    }
    ASSERT_EQ_INT(1, json_ready(&cr.json));

    controller_process(&cr);
    ASSERT_EQ_INT(1, observer_calls);
    ASSERT_EQ_U8((uint8_t)'A', observed_pin.port);
    ASSERT_EQ_U8(3U, observed_pin.position);
    ASSERT_EQ_U8(1U, observed_pin.dir);
    ASSERT_EQ_U8(1U, observed_pin.val);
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
    RUN_TEST(test_json_push_char_recovers_from_out_of_range_end_ptr);
    RUN_TEST(test_json_push_char_prevents_brace_counter_underflow);
    RUN_TEST(test_controller_process_rejects_dangling_key_without_oob);
    RUN_TEST(test_controller_process_handles_unterminated_buffer_safely);
    RUN_TEST(test_controller_null_pointer_guards);
    RUN_TEST(test_json_push_char_ignores_embedded_nul_bytes);
    TEST_SUMMARY("test_controller");
}
