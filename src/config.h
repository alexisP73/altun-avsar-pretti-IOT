#ifndef CONFIG_H
#define CONFIG_H

// --- Capteur DHT22 ---
#define DHTPIN 4
#define DHTTYPE DHT22

// --- Broches ---
#define LED_PIN 2
#define TOUCH_PIN 15
#define TOUCH_THRESHOLD 30

// --- Seuils ---
#define HUMIDITY_THRESHOLD 60.0

// --- Timings (en ms) ---
#define SENSOR_READ_INTERVAL 6000
#define WEB_SERVER_DELAY 10
#define SUPERVISION_DELAY 500
#define NETWORK_CHECK_INTERVAL 10000

// --- WiFi ---
extern const char* WIFI_SSID;
extern const char* WIFI_PASSWORD;

// --- InfluxDB ---
#define INFLUXDB_URL "http://172.20.10.3:8086"
#define INFLUXDB_TOKEN "flHZqjWN6To6FFylwos6E6RE-AEaAYZp7IeJmwS4F4xRkf5ltvQnLNzxHtfMIeCI8x3ybV1XpIsT8B02bvS-jw=="
#define INFLUXDB_ORG "PAA"
#define INFLUXDB_BUCKET "PAA"

// --- Stockage ---
#define SENSOR_QUEUE_SIZE 5
#define MAX_BUFFER_LINES 100
#define DATA_FILE "/data.csv"

#define WEB_USERNAME "admin"
#define WEB_PASSWORD "esp32iot"

// Validation des données capteur
#define HUMIDITY_MIN 0.0
#define HUMIDITY_MAX 100.0
#define TEMPERATURE_MIN -40.0
#define TEMPERATURE_MAX 80.0

// Commandes API valides (whitelist)
#define CMD_LED_ON "led_on"
#define CMD_LED_OFF "led_off"
#define CMD_REBOOT "reboot"

//monitoring
#define MONITOR_INTERVAL 2000

#endif