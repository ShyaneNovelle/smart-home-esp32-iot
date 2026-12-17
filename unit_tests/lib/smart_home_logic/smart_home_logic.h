#ifndef SMART_HOME_LOGIC_H
#define SMART_HOME_LOGIC_H

#include <stddef.h>
#include <stdint.h>

typedef enum {
    CURTAIN_CMD_INVALID = 0,
    CURTAIN_CMD_OPEN,
    CURTAIN_CMD_CLOSE
} curtain_cmd_t;

curtain_cmd_t parse_curtain_command(const char *payload, size_t len);
uint32_t curtain_angle_to_pulse_us(int angle_deg, uint32_t min_us, uint32_t max_us);
int build_influx_payload(char *buf, size_t buf_size, const char *room,
                         float temp_c, float humidity_pct,
                         int motion, int light, int rssi);
const char *get_motion_label(int motion);
const char *get_light_label(int light);

#endif
