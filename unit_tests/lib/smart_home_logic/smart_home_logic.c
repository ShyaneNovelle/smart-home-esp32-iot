#include "smart_home_logic.h"
#include <stdio.h>
#include <string.h>

curtain_cmd_t parse_curtain_command(const char *payload, size_t len) {
    if (payload == NULL || len == 0) {
        return CURTAIN_CMD_INVALID;
    }
    if (len == 13 && strncmp(payload, "OPEN_CURTAINS", 13) == 0) {
        return CURTAIN_CMD_OPEN;
    }
    if (len == 14 && strncmp(payload, "CLOSE_CURTAINS", 14) == 0) {
        return CURTAIN_CMD_CLOSE;
    }
    return CURTAIN_CMD_INVALID;
}

uint32_t curtain_angle_to_pulse_us(int angle_deg, uint32_t min_us, uint32_t max_us) {
    if (angle_deg <= 0) {
        return min_us;
    }
    if (angle_deg >= 180) {
        return max_us;
    }
    return min_us + ((uint32_t)angle_deg * (max_us - min_us)) / 180U;
}

int build_influx_payload(char *buf, size_t buf_size, const char *room,
                         float temp_c, float humidity_pct,
                         int motion, int light, int rssi) {
    if (buf == NULL || buf_size == 0 || room == NULL || room[0] == '\0') {
        return -1;
    }
    int motion_bit = (motion != 0) ? 1 : 0;
    int light_bit = (light != 0) ? 1 : 0;
    int written = snprintf(
        buf, buf_size,
        "smart_home,room=%s temperature=%.1f,humidity=%.1f,motion=%di,light=%di,rssi=%di",
        room, temp_c, humidity_pct, motion_bit, light_bit, rssi);

    if (written < 0 || (size_t)written >= buf_size) {
        return -1;
    }
    return written;
}

const char *get_motion_label(int motion) {
    return (motion != 0) ? "Detected" : "Not Detected";
}

const char *get_light_label(int light) {
    return (light != 0) ? "Bright" : "Dark";
}
