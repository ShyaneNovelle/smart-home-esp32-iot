#include <stdio.h>
#include <stdint.h>
#include <stdbool.h>
#include <string.h>

#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"

#include "esp_log.h"
#include "esp_err.h"
#include "esp_timer.h"
#include "esp_wifi.h"
#include "esp_event.h"
#include "esp_netif.h"
#include "nvs_flash.h"
#include "driver/gpio.h"
#include "driver/ledc.h"
#include "mqtt_client.h"

#include "app_config.h"

static const char *TAG = ROOM_NAME;

#define DHT11_TIMEOUT_US   200
#define SERVO_DUTY_CLOSED  205
#define SERVO_DUTY_OPEN    614

typedef struct {
    float temperature;
    float humidity;
    int motion;
    int light;
    int rssi;
    bool valid;
} sensor_data_t;

typedef enum {
    SERVO_CMD_CLOSE = 0,
    SERVO_CMD_OPEN  = 1
} servo_cmd_t;

static QueueHandle_t sensor_queue = NULL;
static QueueHandle_t servo_queue = NULL;
static esp_mqtt_client_handle_t mqtt_client = NULL;
static bool wifi_connected = false;
static bool mqtt_connected = false;
static portMUX_TYPE dht_mux = portMUX_INITIALIZER_UNLOCKED;

static void mqtt_init(void);

/* ---------------- SERVO (SG90 on GPIO 18) ---------------- */

static void set_servo_duty(uint32_t duty)
{
    ledc_set_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0, duty);
    ledc_update_duty(LEDC_LOW_SPEED_MODE, LEDC_CHANNEL_0);
}

static void configure_servo(void)
{
    ledc_timer_config_t ledc_timer = {
        .speed_mode      = LEDC_LOW_SPEED_MODE,
        .duty_resolution = LEDC_TIMER_13_BIT,
        .timer_num       = LEDC_TIMER_0,
        .freq_hz         = 50,
        .clk_cfg         = LEDC_AUTO_CLK
    };
    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));

    ledc_channel_config_t ledc_channel = {
        .speed_mode = LEDC_LOW_SPEED_MODE,
        .channel    = LEDC_CHANNEL_0,
        .timer_sel  = LEDC_TIMER_0,
        .intr_type  = LEDC_INTR_DISABLE,
        .gpio_num   = SERVO_GPIO,
        .duty       = SERVO_DUTY_CLOSED,
        .hpoint     = 0
    };
    ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel));
    set_servo_duty(SERVO_DUTY_CLOSED);
}

static void publish_curtain_status(const char *status)
{
    if (mqtt_client != NULL && mqtt_connected) {
        esp_mqtt_client_publish(mqtt_client, MQTT_CURTAIN_STAT_TOPIC, status, 0, 1, 1);
    }
}

static void handle_curtain_command(const char *topic, int topic_len, const char *data, int data_len)
{
    if (topic_len != (int)strlen(MQTT_CURTAIN_SET_TOPIC) ||
        strncmp(topic, MQTT_CURTAIN_SET_TOPIC, topic_len) != 0) {
        ESP_LOGW(TAG, "Ignored unexpected topic: %.*s", topic_len, topic);
        return;
    }

    char payload[32] = {0};
    int copy_len = (data_len < (int)sizeof(payload) - 1) ? data_len : (int)sizeof(payload) - 1;
    memcpy(payload, data, copy_len);

    while (copy_len > 0 && (payload[copy_len - 1] == '\n' || payload[copy_len - 1] == '\r' || payload[copy_len - 1] == ' ')) {
        payload[--copy_len] = '\0';
    }

    if (strcmp(payload, "OPEN_CURTAINS") == 0) {
        servo_cmd_t cmd = SERVO_CMD_OPEN;
        xQueueSend(servo_queue, &cmd, 0);
        ESP_LOGI(TAG, "Valid command received: OPEN_CURTAINS");
    } else if (strcmp(payload, "CLOSE_CURTAINS") == 0) {
        servo_cmd_t cmd = SERVO_CMD_CLOSE;
        xQueueSend(servo_queue, &cmd, 0);
        ESP_LOGI(TAG, "Valid command received: CLOSE_CURTAINS");
    } else {
        ESP_LOGW(TAG, "Rejected malformed/unsupported payload: '%s'", payload);
    }
}

/* ---------------- WIFI ---------------- */

static void set_fallback_dns(void)
{
    esp_netif_t *netif = esp_netif_get_handle_from_ifkey("WIFI_STA_DEF");
    if (netif != NULL) {
        esp_netif_dns_info_t dns = {0};
        dns.ip.u_addr.ip4.addr = ESP_IP4TOADDR(8, 8, 8, 8);
        dns.ip.type = ESP_IPADDR_TYPE_V4;
        esp_netif_set_dns_info(netif, ESP_NETIF_DNS_MAIN, &dns);
        ESP_LOGI(TAG, "Primary DNS set to 8.8.8.8");
    }
}

static void wifi_event_handler(
    void *arg,
    esp_event_base_t event_base,
    int32_t event_id,
    void *event_data
)
{
    if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_START) {
        ESP_LOGI(TAG, "Connecting to Wi-Fi...");
        esp_wifi_connect();
    } else if (event_base == WIFI_EVENT && event_id == WIFI_EVENT_STA_DISCONNECTED) {
        wifi_connected = false;
        mqtt_connected = false;
        ESP_LOGW(TAG, "Wi-Fi disconnected. Reconnecting...");
        esp_wifi_connect();
    } else if (event_base == IP_EVENT && event_id == IP_EVENT_STA_GOT_IP) {
        ip_event_got_ip_t *event = (ip_event_got_ip_t *)event_data;
        wifi_connected = true;
        ESP_LOGI(TAG, "Wi-Fi connected | IP: " IPSTR, IP2STR(&event->ip_info.ip));

        set_fallback_dns();

        if (mqtt_client == NULL) {
            mqtt_init();
        }
    }
}

static void wifi_init(void)
{
    esp_err_t ret = nvs_flash_init();
    if (ret == ESP_ERR_NVS_NO_FREE_PAGES || ret == ESP_ERR_NVS_NEW_VERSION_FOUND) {
        ESP_ERROR_CHECK(nvs_flash_erase());
        ESP_ERROR_CHECK(nvs_flash_init());
    } else {
        ESP_ERROR_CHECK(ret);
    }

    ESP_ERROR_CHECK(esp_netif_init());
    ESP_ERROR_CHECK(esp_event_loop_create_default());
    esp_netif_create_default_wifi_sta();

    wifi_init_config_t cfg = WIFI_INIT_CONFIG_DEFAULT();
    ESP_ERROR_CHECK(esp_wifi_init(&cfg));

    ESP_ERROR_CHECK(esp_event_handler_register(WIFI_EVENT, ESP_EVENT_ANY_ID, &wifi_event_handler, NULL));
    ESP_ERROR_CHECK(esp_event_handler_register(IP_EVENT, IP_EVENT_STA_GOT_IP, &wifi_event_handler, NULL));

    wifi_config_t wifi_config = {0};
    strncpy((char *)wifi_config.sta.ssid, WIFI_SSID, sizeof(wifi_config.sta.ssid) - 1);
    strncpy((char *)wifi_config.sta.password, WIFI_PASS, sizeof(wifi_config.sta.password) - 1);
    wifi_config.sta.threshold.authmode = WIFI_AUTH_WPA2_PSK;

    ESP_ERROR_CHECK(esp_wifi_set_mode(WIFI_MODE_STA));
    ESP_ERROR_CHECK(esp_wifi_set_config(WIFI_IF_STA, &wifi_config));
    ESP_ERROR_CHECK(esp_wifi_start());
}

static int get_wifi_rssi(void)
{
    wifi_ap_record_t ap_info;
    return (esp_wifi_sta_get_ap_info(&ap_info) == ESP_OK) ? ap_info.rssi : 0;
}

/* ---------------- MQTT ---------------- */

static void mqtt_event_handler(
    void *handler_args,
    esp_event_base_t base,
    int32_t event_id,
    void *event_data
)
{
    esp_mqtt_event_handle_t event = event_data;

    switch ((esp_mqtt_event_id_t)event_id) {
        case MQTT_EVENT_CONNECTED:
            mqtt_connected = true;
            ESP_LOGI(TAG, "Connected to Railway MQTT | Sensor Topic: %s", MQTT_SENSOR_TOPIC);
            esp_mqtt_client_subscribe(mqtt_client, MQTT_CURTAIN_SET_TOPIC, 1);
            publish_curtain_status("CLOSED");
            ESP_LOGI(TAG, "Subscribed to %s", MQTT_CURTAIN_SET_TOPIC);
            break;

        case MQTT_EVENT_DISCONNECTED:
            mqtt_connected = false;
            ESP_LOGW(TAG, "MQTT disconnected. Reconnecting...");
            break;

        case MQTT_EVENT_DATA:
            handle_curtain_command(event->topic, event->topic_len, event->data, event->data_len);
            break;

        case MQTT_EVENT_ERROR:
            mqtt_connected = false;
            ESP_LOGE(TAG, "MQTT connection error.");
            break;

        default:
            break;
    }
}

static void mqtt_init(void)
{
    esp_mqtt_client_config_t mqtt_cfg = {
        .broker.address.uri = MQTT_BROKER_URI,
        .credentials.username = MQTT_USERNAME,
        .credentials.authentication.password = MQTT_PASSWORD,
        .network.reconnect_timeout_ms = 3000,
    };

    mqtt_client = esp_mqtt_client_init(&mqtt_cfg);
    if (mqtt_client == NULL) {
        ESP_LOGE(TAG, "Failed to initialize MQTT client");
        return;
    }

    ESP_ERROR_CHECK(esp_mqtt_client_register_event(mqtt_client, ESP_EVENT_ANY_ID, mqtt_event_handler, NULL));
    ESP_ERROR_CHECK(esp_mqtt_client_start(mqtt_client));
}

/* ---------------- DHT11 ---------------- */

static bool wait_for_level(int pin, int level, int timeout_us)
{
    int64_t start = esp_timer_get_time();
    while (gpio_get_level(pin) != level) {
        if ((esp_timer_get_time() - start) > timeout_us) {
            return false;
        }
    }
    return true;
}

static bool dht11_read_bit(int *bit)
{
    if (!wait_for_level(DHT11_GPIO, 0, DHT11_TIMEOUT_US)) {
        return false;
    }
    if (!wait_for_level(DHT11_GPIO, 1, DHT11_TIMEOUT_US)) {
        return false;
    }

    int64_t high_start = esp_timer_get_time();
    if (!wait_for_level(DHT11_GPIO, 0, DHT11_TIMEOUT_US)) {
        return false;
    }

    int64_t high_duration = esp_timer_get_time() - high_start;
    *bit = (high_duration > 45) ? 1 : 0;
    return true;
}

static bool dht11_read(float *temperature, float *humidity)
{
    uint8_t bytes[5] = {0};

    gpio_set_level(DHT11_GPIO, 0);
    vTaskDelay(pdMS_TO_TICKS(20));

    taskENTER_CRITICAL(&dht_mux);
    gpio_set_level(DHT11_GPIO, 1);

    if (!wait_for_level(DHT11_GPIO, 0, DHT11_TIMEOUT_US) ||
        !wait_for_level(DHT11_GPIO, 1, DHT11_TIMEOUT_US) ||
        !wait_for_level(DHT11_GPIO, 0, DHT11_TIMEOUT_US)) {
        taskEXIT_CRITICAL(&dht_mux);
        return false;
    }

    for (int i = 0; i < 40; i++) {
        int bit = 0;
        if (!dht11_read_bit(&bit)) {
            taskEXIT_CRITICAL(&dht_mux);
            return false;
        }
        bytes[i / 8] <<= 1;
        bytes[i / 8] |= bit;
    }
    taskEXIT_CRITICAL(&dht_mux);

    uint8_t checksum = (uint8_t)(bytes[0] + bytes[1] + bytes[2] + bytes[3]);
    if (checksum != bytes[4]) {
        ESP_LOGW(TAG, "DHT11 checksum error");
        return false;
    }

    *humidity = (float)bytes[0] + ((float)bytes[1] * 0.1f);
    *temperature = (float)bytes[2] + ((float)bytes[3] * 0.1f);
    return true;
}

/* ---------------- HARDWARE & TASKS ---------------- */

static void configure_inputs(void)
{
    gpio_config_t sensor_config = {
        .pin_bit_mask = (1ULL << PIR_GPIO) | (1ULL << LDR_GPIO),
        .mode = GPIO_MODE_INPUT,
        .pull_up_en = GPIO_PULLUP_DISABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    ESP_ERROR_CHECK(gpio_config(&sensor_config));

    gpio_config_t dht_config = {
        .pin_bit_mask = (1ULL << DHT11_GPIO),
        .mode = GPIO_MODE_INPUT_OUTPUT_OD,
        .pull_up_en = GPIO_PULLUP_ENABLE,
        .pull_down_en = GPIO_PULLDOWN_DISABLE,
        .intr_type = GPIO_INTR_DISABLE
    };
    ESP_ERROR_CHECK(gpio_config(&dht_config));
    gpio_set_level(DHT11_GPIO, 1);
}

static void sensor_task(void *arg)
{
    ESP_LOGI(TAG, "DHT11 DATA idle level: %d", gpio_get_level(DHT11_GPIO));

    float temp = 0.0f;
    float hum = 0.0f;
    bool has_valid_dht = false;
    int tick_count = 0;

    while (1) {
        int pir_state = gpio_get_level(PIR_GPIO);
        int ldr_state = (gpio_get_level(LDR_GPIO) == 0) ? 1 : 0; // 1 = Bright, 0 = Dark
        int rssi = get_wifi_rssi();

        if (tick_count % 2 == 0) {
            float new_temp = 0.0f;
            float new_hum = 0.0f;
            if (dht11_read(&new_temp, &new_hum) &&
                new_temp >= 0.0f && new_temp <= 60.0f &&
                new_hum >= 10.0f && new_hum <= 100.0f) {
                temp = new_temp;
                hum = new_hum;
                has_valid_dht = true;
            } else {
                ESP_LOGW(TAG, "room=%s DHT11=READ_RETRY motion=%d light=%d",
                         ROOM_NAME, pir_state, ldr_state);
            }
        }
        tick_count++;

        if (has_valid_dht) {
            sensor_data_t reading = {
                .temperature = temp,
                .humidity = hum,
                .motion = pir_state,
                .light = ldr_state,
                .rssi = rssi,
                .valid = true
            };
            xQueueOverwrite(sensor_queue, &reading);

            ESP_LOGI(TAG, "room=%s temp=%.1f C hum=%.1f %% motion=%d light=%d rssi=%d dBm",
                     ROOM_NAME, temp, hum, pir_state, ldr_state, rssi);
        }

        vTaskDelay(pdMS_TO_TICKS(SENSOR_READ_PERIOD_MS));
    }
}

static void mqtt_publish_task(void *arg)
{
    sensor_data_t reading;
    char payload[180];

    while (1) {
        if (wifi_connected && mqtt_connected && mqtt_client != NULL) {
            if (xQueuePeek(sensor_queue, &reading, pdMS_TO_TICKS(100)) == pdTRUE && reading.valid) {
                snprintf(
                    payload,
                    sizeof(payload),
                    "smart_home,room=%s temperature=%.1f,humidity=%.1f,motion=%di,light=%di,rssi=%di",
                    ROOM_NAME,
                    reading.temperature,
                    reading.humidity,
                    reading.motion,
                    reading.light,
                    reading.rssi
                );

                int msg_id = esp_mqtt_client_publish(mqtt_client, MQTT_SENSOR_TOPIC, payload, 0, 1, 0);
                if (msg_id >= 0) {
                    ESP_LOGI(TAG, "Published -> %s | %s", MQTT_SENSOR_TOPIC, payload);
                } else {
                    ESP_LOGE(TAG, "MQTT publish failed.");
                }
            }
        } else {
            ESP_LOGW(TAG, "Waiting for Wi-Fi/MQTT connection...");
        }

        vTaskDelay(pdMS_TO_TICKS(MQTT_PUB_PERIOD_MS));
    }
}

static void servo_task(void *arg)
{
    servo_cmd_t cmd;
    bool is_open = false;

    while (1) {
        TickType_t wait_ticks = is_open ? pdMS_TO_TICKS(CURTAIN_AUTO_CLOSE_MS) : portMAX_DELAY;

        if (xQueueReceive(servo_queue, &cmd, wait_ticks) == pdTRUE) {
            if (cmd == SERVO_CMD_OPEN) {
                ESP_LOGI(TAG, "Opening Living Room curtains (90 deg)");
                set_servo_duty(SERVO_DUTY_OPEN);
                is_open = true;
                publish_curtain_status("OPEN");
            } else if (cmd == SERVO_CMD_CLOSE) {
                ESP_LOGI(TAG, "Closing Living Room curtains (0 deg)");
                set_servo_duty(SERVO_DUTY_CLOSED);
                is_open = false;
                publish_curtain_status("CLOSED");
            }
        } else if (is_open) {
            ESP_LOGI(TAG, "Auto-return delay elapsed: closing Living Room curtains (0 deg)");
            set_servo_duty(SERVO_DUTY_CLOSED);
            is_open = false;
            publish_curtain_status("CLOSED");
        }
    }
}

/* ---------------- MAIN ---------------- */

void app_main(void)
{
    ESP_LOGI(TAG, "Starting %s node (DHT11=%d, PIR=%d, LDR=%d, SERVO=%d)",
             ROOM_NAME, DHT11_GPIO, PIR_GPIO, LDR_GPIO, SERVO_GPIO);

    sensor_queue = xQueueCreate(1, sizeof(sensor_data_t));
    servo_queue = xQueueCreate(5, sizeof(servo_cmd_t));

    configure_inputs();
    configure_servo();
    wifi_init();

    xTaskCreate(sensor_task, "sensor_task", 4096, NULL, 5, NULL);
    xTaskCreate(mqtt_publish_task, "mqtt_publish_task", 4096, NULL, 4, NULL);
    xTaskCreate(servo_task, "servo_task", 3072, NULL, 6, NULL);
}