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

    for (char p = 'A'; p <= 'D'; p++) {
        for (char pos = 0; pos < 8; pos++) {
            port_t out = {0};
            ASSERT_EQ_CHAR(0, model_get_pin(p, pos, &out));
            ASSERT_EQ_CHAR(p, out.port);
            ASSERT_EQ_CHAR(pos, out.position);
            ASSERT_EQ_CHAR(0, out.dir);
            ASSERT_EQ_CHAR(0, out.val);
        }
    }
}

TEST_CASE(test_model_init_allows_null_observer) {
    reset_test_state();
    avr_eeprom_simulate_erased = 1;

    model_init(NULL);

    port_t out = {0};
    ASSERT_EQ_CHAR(0, model_get_pin('B', 3, &out));
    ASSERT_EQ_CHAR('B', out.port);
    ASSERT_EQ_CHAR(3, out.position);
    ASSERT_EQ_CHAR(0, out.dir);
    ASSERT_EQ_CHAR(0, out.val);
}

TEST_CASE(test_model_update_pin_updates_ram_and_notifies_observer) {
    reset_test_state();
    avr_eeprom_simulate_erased = 1;
    model_init(spy_observer);

    observer_call_count = 0;
    avr_eeprom_write_count = 0;

    port_t cfg = {.port = 'A', .position = 5, .dir = 1, .val = 1};
    ASSERT_EQ_CHAR(0, model_update_pin(&cfg));
    ASSERT_EQ_INT(1, observer_call_count);
    ASSERT_EQ_INT(0, (int)avr_eeprom_write_count);
    ASSERT_EQ_CHAR('A', last_observed_pin.port);
    ASSERT_EQ_CHAR(5, last_observed_pin.position);
    ASSERT_EQ_CHAR(1, last_observed_pin.dir);
    ASSERT_EQ_CHAR(1, last_observed_pin.val);

    port_t stored = {0};
    ASSERT_EQ_CHAR(0, model_get_pin('A', 5, &stored));
    ASSERT_EQ_CHAR(1, stored.dir);
    ASSERT_EQ_CHAR(1, stored.val);
}

TEST_CASE(test_model_update_pin_rejects_invalid_port_or_position) {
    reset_test_state();
    model_init(spy_observer);
    observer_call_count = 0;

    port_t bad_port_high = {.port = 'E', .position = 0, .dir = 1, .val = 1};
    port_t bad_port_low = {.port = '@', .position = 0, .dir = 1, .val = 1};
    port_t bad_pos = {.port = 'A', .position = 8, .dir = 1, .val = 1};

    ASSERT_EQ_CHAR((char)-1, model_update_pin(&bad_port_high));
    ASSERT_EQ_CHAR((char)-1, model_update_pin(&bad_port_low));
    ASSERT_EQ_CHAR((char)-1, model_update_pin(&bad_pos));
    ASSERT_EQ_INT(0, observer_call_count);
}

TEST_CASE(test_model_update_pin_fails_without_observer) {
    reset_test_state();
    model_init(NULL);

    port_t cfg = {.port = 'A', .position = 0, .dir = 1, .val = 1};
    ASSERT_EQ_CHAR((char)-1, model_update_pin(&cfg));
}

TEST_CASE(test_model_update_and_persist_pin_survives_reinit) {
    reset_test_state();
    avr_eeprom_simulate_erased = 1;
    model_init(spy_observer);

    /* Now let reads return real persisted in-memory EEPROM values */
    avr_eeprom_simulate_erased = 0;
    avr_eeprom_write_count = 0;

    port_t cfg = {.port = 'D', .position = 6, .dir = 1, .val = 1};
    ASSERT_EQ_CHAR(0, model_update_and_persist_pin(&cfg));
    ASSERT_EQ_INT(1, (int)avr_eeprom_write_count);

    /* Re-initialize model from EEPROM and verify persisted pin state */
    avr_eeprom_write_count = 0;
    model_init(spy_observer);
    ASSERT_EQ_INT(0, (int)avr_eeprom_write_count);

    port_t reloaded = {0};
    ASSERT_EQ_CHAR(0, model_get_pin('D', 6, &reloaded));
    ASSERT_EQ_CHAR('D', reloaded.port);
    ASSERT_EQ_CHAR(6, reloaded.position);
    ASSERT_EQ_CHAR(1, reloaded.dir);
    ASSERT_EQ_CHAR(1, reloaded.val);
}

TEST_CASE(test_model_get_pin_rejects_out_of_range) {
    reset_test_state();
    model_init(spy_observer);

    port_t out = {0};
    ASSERT_EQ_CHAR((char)-1, model_get_pin('Z', 0, &out));
    ASSERT_EQ_CHAR((char)-1, model_get_pin('A', 8, &out));
    ASSERT_EQ_CHAR((char)-1, model_get_pin('A', (char)-5, &out));
}

TEST_CASE(test_model_rejects_null_pointers_and_negative_positions) {
    reset_test_state();
    model_init(spy_observer);
    observer_call_count = 0;

    ASSERT_EQ_CHAR((char)-1, model_update_pin(NULL));
    ASSERT_EQ_CHAR((char)-1, model_update_and_persist_pin(NULL));
    ASSERT_EQ_CHAR((char)-1, model_get_pin('A', 0, NULL));

    port_t neg_pos = {.port = 'A', .position = (char)-5, .dir = 1, .val = 1};
    ASSERT_EQ_CHAR((char)-1, model_update_pin(&neg_pos));
    ASSERT_EQ_CHAR((char)-1, model_update_and_persist_pin(&neg_pos));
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
