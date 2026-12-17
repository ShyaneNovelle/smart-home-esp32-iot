#include <unity.h>
#include "smart_home_logic.h"

void setUp(void) {}
void tearDown(void) {}

void test_parse_curtain_command_valid(void) {
    TEST_ASSERT_EQUAL_INT(CURTAIN_CMD_OPEN, parse_curtain_command("OPEN_CURTAINS", 13));
    TEST_ASSERT_EQUAL_INT(CURTAIN_CMD_CLOSE, parse_curtain_command("CLOSE_CURTAINS", 14));
}

void test_parse_curtain_command_invalid(void) {
    TEST_ASSERT_EQUAL_INT(CURTAIN_CMD_INVALID, parse_curtain_command("INVALID_CMD", 11));
    TEST_ASSERT_EQUAL_INT(CURTAIN_CMD_INVALID, parse_curtain_command("open_curtains", 13));
    TEST_ASSERT_EQUAL_INT(CURTAIN_CMD_INVALID, parse_curtain_command("OPEN_CURTAINS_EXTRA", 19));
    TEST_ASSERT_EQUAL_INT(CURTAIN_CMD_INVALID, parse_curtain_command("", 0));
    TEST_ASSERT_EQUAL_INT(CURTAIN_CMD_INVALID, parse_curtain_command(NULL, 5));
}

void test_curtain_angle_to_pulse_us(void) {
    TEST_ASSERT_EQUAL_UINT32(500, curtain_angle_to_pulse_us(0, 500, 2400));
    TEST_ASSERT_EQUAL_UINT32(1450, curtain_angle_to_pulse_us(90, 500, 2400));
    TEST_ASSERT_EQUAL_UINT32(2400, curtain_angle_to_pulse_us(180, 500, 2400));
    TEST_ASSERT_EQUAL_UINT32(500, curtain_angle_to_pulse_us(-15, 500, 2400));
    TEST_ASSERT_EQUAL_UINT32(2400, curtain_angle_to_pulse_us(220, 500, 2400));
}

void test_build_influx_payload_all_rooms(void) {
    char payload[160];

    TEST_ASSERT_GREATER_THAN_INT(0, build_influx_payload(payload, sizeof(payload), "bathroom", 28.0f, 86.6f, 0, 0, -62));
    TEST_ASSERT_EQUAL_STRING(
        "smart_home,room=bathroom temperature=28.0,humidity=86.6,motion=0i,light=0i,rssi=-62i",
        payload);

    TEST_ASSERT_GREATER_THAN_INT(0, build_influx_payload(payload, sizeof(payload), "bedroom", 26.0f, 58.0f, 0, 0, -56));
    TEST_ASSERT_EQUAL_STRING(
        "smart_home,room=bedroom temperature=26.0,humidity=58.0,motion=0i,light=0i,rssi=-56i",
        payload);

    TEST_ASSERT_GREATER_THAN_INT(0, build_influx_payload(payload, sizeof(payload), "kitchen", 29.5f, 68.0f, 1, 1, -60));
    TEST_ASSERT_EQUAL_STRING(
        "smart_home,room=kitchen temperature=29.5,humidity=68.0,motion=1i,light=1i,rssi=-60i",
        payload);

    TEST_ASSERT_GREATER_THAN_INT(0, build_influx_payload(payload, sizeof(payload), "living_room", 31.2f, 65.0f, 1, 1, -58));
    TEST_ASSERT_EQUAL_STRING(
        "smart_home,room=living_room temperature=31.2,humidity=65.0,motion=1i,light=1i,rssi=-58i",
        payload);
}

void test_build_influx_payload_guards(void) {
    char tiny_buf[20];
    char payload[160];
    TEST_ASSERT_EQUAL_INT(-1, build_influx_payload(tiny_buf, sizeof(tiny_buf), "living_room", 31.2f, 65.0f, 0, 0, -60));
    TEST_ASSERT_EQUAL_INT(-1, build_influx_payload(payload, sizeof(payload), "", 31.2f, 65.0f, 0, 0, -60));
    TEST_ASSERT_EQUAL_INT(-1, build_influx_payload(payload, sizeof(payload), NULL, 31.2f, 65.0f, 0, 0, -60));
}

void test_sensor_state_labels(void) {
    TEST_ASSERT_EQUAL_STRING("Detected", get_motion_label(1));
    TEST_ASSERT_EQUAL_STRING("Not Detected", get_motion_label(0));
    TEST_ASSERT_EQUAL_STRING("Bright", get_light_label(1));
    TEST_ASSERT_EQUAL_STRING("Dark", get_light_label(0));
}

int main(void) {
    UNITY_BEGIN();
    RUN_TEST(test_parse_curtain_command_valid);
    RUN_TEST(test_parse_curtain_command_invalid);
    RUN_TEST(test_curtain_angle_to_pulse_us);
    RUN_TEST(test_build_influx_payload_all_rooms);
    RUN_TEST(test_build_influx_payload_guards);
    RUN_TEST(test_sensor_state_labels);
    return UNITY_END();
}
