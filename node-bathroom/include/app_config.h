#pragma once

#define ROOM_NAME               "bathroom"

#define WIFI_SSID               "sheng"
#define WIFI_PASS               "hammurabicode"

#define MQTT_BROKER_URI         "mqtt://altaria.proxy.rlwy.net:10559"
#define MQTT_USERNAME           "smartuser"
#define MQTT_PASSWORD           "smartpass123"
#define MQTT_SENSOR_TOPIC       "smart-home/sensors/" ROOM_NAME

#define DHT11_GPIO              4
#define PIR_GPIO                27
#define LDR_GPIO                26

#define SENSOR_READ_PERIOD_MS   1000
#define MQTT_PUB_PERIOD_MS      2000