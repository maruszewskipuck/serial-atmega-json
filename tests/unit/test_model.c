/**
 * @file test_model.c
 * @brief Unit tests for model.c (pin state management, observer callbacks, EEPROM persistence).
 */
#include "avr/eeprom.h"
#include "model.h"
#include "test_framework.h"

static int observer_call_count = 0;
static port_t last_observed_pin;

static int spy_observer(port_t *changed_pin) {
    observer_call_count++;
    if (changed_pin) {
        last_observed_pin = *changed_pin;
    }
    return 0;
}

static void reset_test_state(void) {
    avr_eeprom_mock_reset();
    observer_call_count = 0;
    memset(&last_observed_pin, 0, sizeof(last_observed_pin));
}

TEST_CASE(test_model_init_populates_defaults_from_erased_eeprom) {
    reset_test_state();
    avr_eeprom_simulate_erased = 1;

    model_init(spy_observer);

    ASSERT_EQ_INT(32, observer_call_count);
    ASSERT_EQ_INT(32, (int)avr_eeprom_read_count);
    ASSERT_EQ_INT(32, (int)avr_eeprom_write_count);

    for (uint8_t p = (uint8_t)'A'; p <= (uint8_t)'D'; p++) {
        for (uint8_t pos = 0U; pos < 8U; pos++) {
            port_t out = {0};
            ASSERT_EQ_U8(0U, model_get_pin((char)p, (char)pos, &out));
            ASSERT_EQ_U8(p, out.port);
            ASSERT_EQ_U8(pos, out.position);
            ASSERT_EQ_U8(0U, out.dir);
            ASSERT_EQ_U8(0U, out.val);
        }
    }
}

TEST_CASE(test_model_init_allows_null_observer) {
    reset_test_state();
    avr_eeprom_simulate_erased = 1;

    model_init(NULL);

    port_t out = {0};
    ASSERT_EQ_U8(0U, model_get_pin((char)(uint8_t)'B', (char)(uint8_t)3U, &out));
    ASSERT_EQ_U8((uint8_t)'B', out.port);
    ASSERT_EQ_U8(3U, out.position);
    ASSERT_EQ_U8(0U, out.dir);
    ASSERT_EQ_U8(0U, out.val);
}

TEST_CASE(test_model_update_pin_updates_ram_and_notifies_observer) {
    reset_test_state();
    avr_eeprom_simulate_erased = 1;
    model_init(spy_observer);

    observer_call_count = 0;
    avr_eeprom_write_count = 0;

    port_t cfg = {.port = (char)(uint8_t)'A', .position = (char)(uint8_t)5U, .dir = 1, .val = 1};
    ASSERT_EQ_U8(0U, model_update_pin(&cfg));
    ASSERT_EQ_INT(1, observer_call_count);
    ASSERT_EQ_INT(0, (int)avr_eeprom_write_count);
    ASSERT_EQ_U8((uint8_t)'A', last_observed_pin.port);
    ASSERT_EQ_U8(5U, last_observed_pin.position);
    ASSERT_EQ_U8(1U, last_observed_pin.dir);
    ASSERT_EQ_U8(1U, last_observed_pin.val);

    port_t stored = {0};
    ASSERT_EQ_U8(0U, model_get_pin((char)(uint8_t)'A', (char)(uint8_t)5U, &stored));
    ASSERT_EQ_U8(1U, stored.dir);
    ASSERT_EQ_U8(1U, stored.val);
}

TEST_CASE(test_model_update_pin_rejects_invalid_port_or_position) {
    reset_test_state();
    model_init(spy_observer);
    observer_call_count = 0;

    port_t bad_port_high = {.port = (char)(uint8_t)'E', .position = 0, .dir = 1, .val = 1};
    port_t bad_port_low = {.port = (char)(uint8_t)'@', .position = 0, .dir = 1, .val = 1};
    port_t bad_pos = {.port = (char)(uint8_t)'A', .position = (char)(uint8_t)8U, .dir = 1, .val = 1};

    ASSERT_EQ_U8((uint8_t)-1, model_update_pin(&bad_port_high));
    ASSERT_EQ_U8((uint8_t)-1, model_update_pin(&bad_port_low));
    ASSERT_EQ_U8((uint8_t)-1, model_update_pin(&bad_pos));
    ASSERT_EQ_INT(0, observer_call_count);
}

TEST_CASE(test_model_update_pin_fails_without_observer) {
    reset_test_state();
    model_init(NULL);

    port_t cfg = {.port = (char)(uint8_t)'A', .position = 0, .dir = 1, .val = 1};
    ASSERT_EQ_U8((uint8_t)-1, model_update_pin(&cfg));
}

TEST_CASE(test_model_update_and_persist_pin_survives_reinit) {
    reset_test_state();
    avr_eeprom_simulate_erased = 1;
    model_init(spy_observer);

    /* Now let reads return real persisted in-memory EEPROM values */
    avr_eeprom_simulate_erased = 0;
    avr_eeprom_write_count = 0;

    port_t cfg = {.port = (char)(uint8_t)'D', .position = (char)(uint8_t)6U, .dir = 1, .val = 1};
    ASSERT_EQ_U8(0U, model_update_and_persist_pin(&cfg));
    ASSERT_EQ_INT(1, (int)avr_eeprom_write_count);

    /* Re-initialize model from EEPROM and verify persisted pin state */
    avr_eeprom_write_count = 0;
    model_init(spy_observer);
    ASSERT_EQ_INT(0, (int)avr_eeprom_write_count);

    port_t reloaded = {0};
    ASSERT_EQ_U8(0U, model_get_pin((char)(uint8_t)'D', (char)(uint8_t)6U, &reloaded));
    ASSERT_EQ_U8((uint8_t)'D', reloaded.port);
    ASSERT_EQ_U8(6U, reloaded.position);
    ASSERT_EQ_U8(1U, reloaded.dir);
    ASSERT_EQ_U8(1U, reloaded.val);
}

TEST_CASE(test_model_get_pin_rejects_out_of_range) {
    reset_test_state();
    model_init(spy_observer);

    port_t out = {0};
    ASSERT_EQ_U8((uint8_t)-1, model_get_pin((char)(uint8_t)'Z', 0, &out));
    ASSERT_EQ_U8((uint8_t)-1, model_get_pin((char)(uint8_t)'A', (char)(uint8_t)8U, &out));
    ASSERT_EQ_U8((uint8_t)-1, model_get_pin((char)(uint8_t)'A', (char)(uint8_t)-5, &out));
}

TEST_CASE(test_model_rejects_null_pointers_and_negative_positions) {
    reset_test_state();
    model_init(spy_observer);
    observer_call_count = 0;

    ASSERT_EQ_U8((uint8_t)-1, model_update_pin(NULL));
    ASSERT_EQ_U8((uint8_t)-1, model_update_and_persist_pin(NULL));
    ASSERT_EQ_U8((uint8_t)-1, model_get_pin((char)(uint8_t)'A', 0, NULL));

    port_t neg_pos = {.port = (char)(uint8_t)'A', .position = (char)(uint8_t)-5, .dir = 1, .val = 1};
    ASSERT_EQ_U8((uint8_t)-1, model_update_pin(&neg_pos));
    ASSERT_EQ_U8((uint8_t)-1, model_update_and_persist_pin(&neg_pos));
    ASSERT_EQ_INT(0, observer_call_count);
}

int main(void) {
    RUN_TEST(test_model_init_populates_defaults_from_erased_eeprom);
    RUN_TEST(test_model_init_allows_null_observer);
    RUN_TEST(test_model_update_pin_updates_ram_and_notifies_observer);
    RUN_TEST(test_model_update_pin_rejects_invalid_port_or_position);
    RUN_TEST(test_model_update_pin_fails_without_observer);
    RUN_TEST(test_model_update_and_persist_pin_survives_reinit);
    RUN_TEST(test_model_get_pin_rejects_out_of_range);
    RUN_TEST(test_model_rejects_null_pointers_and_negative_positions);
    TEST_SUMMARY("test_model");
}
