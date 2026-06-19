#include <Arduino.h>
#include <WiFi.h>
#include <DHT.h>
#include <SPIFFS.h>
#include "config.h"
#include "web.h"
#include "tasks.h"

const char* WIFI_SSID = "iPhone";
const char* WIFI_PASSWORD = "olivier73";

extern DHT dht;
extern void IRAM_ATTR onTouch();

void setup() {
  Serial.begin(115200);
  Serial.println("=== DEMARRAGE MISSION 4 - ROBUSTESSE ===");
  
  pinMode(LED_PIN, OUTPUT);
  dht.begin();
  Serial.println("[SETUP] DHT22 initialise");
  
  if (!SPIFFS.begin(true)) {
    Serial.println("[SETUP] ❌ Erreur SPIFFS");
  } else {
    Serial.println("[SETUP] ✅ SPIFFS initialise");
  }
  
  touchAttachInterrupt(TOUCH_PIN, onTouch, TOUCH_THRESHOLD);
  Serial.println("[SETUP] Interruption tactile attachee");
  
  sensorQueue = xQueueCreate(SENSOR_QUEUE_SIZE, sizeof(SensorData));
  if (sensorQueue == NULL) {
    Serial.println("ERREUR: Creation queue echouee!");
    while(1);
  }
  Serial.println("[SETUP] Queue creee");
  
  // Connexion au WiFi iPhone
  Serial.print("Connexion au WiFi");
  WiFi.begin(WIFI_SSID, WIFI_PASSWORD);
  while (WiFi.status() != WL_CONNECTED) {
    vTaskDelay(pdMS_TO_TICKS(500));
    Serial.print(".");
  }
  Serial.println();
  Serial.print("Connecte ! IP : ");
  Serial.println(WiFi.localIP());
  
  server.on("/", handleRoot);
  server.on("/favicon.ico", handleFavicon);
  server.on("/api/command", HTTP_POST, handleApiCommand);
  server.on("/api/data", HTTP_GET, handleApiData);
  server.on("/api/stats", HTTP_GET, handleApiStats);
  server.begin();
  Serial.println("Serveur web demarre !");
  
  // Création des tâches
  xTaskCreatePinnedToCore(taskEmergency, "Emergency", 2048, NULL, 4, &taskEmergencyHandle, 1);
  xTaskCreatePinnedToCore(taskSensors, "Sensors", 4096, NULL, 3, &taskSensorsHandle, 1);
  xTaskCreatePinnedToCore(taskNetwork, "Network", 4096, NULL, 2, &taskNetworkHandle, 0);
  xTaskCreatePinnedToCore(taskWeb, "Web", 8192, NULL, 2, &taskWebHandle, 0);
  xTaskCreatePinnedToCore(taskMQTT, "MQTT", 8192, NULL, 2, &taskMQTTHandle, 0);
  xTaskCreatePinnedToCore(taskSupervision, "Supervision", 2048, NULL, 1, &taskSupervisionHandle, 0);
  xTaskCreatePinnedToCore(taskMonitor, "Monitor", 4096, NULL, 1, &taskMonitorHandle, 0);
  
  Serial.println("Toutes les tâches sont démarrées !");
  Serial.println("[SETUP] Mode robuste actif : offline + replay");
}

void loop() {
  vTaskDelay(portMAX_DELAY);
}