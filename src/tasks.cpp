#include "tasks.h"
#include "config.h"
#include "web.h"
#include <DHT.h>
#include <HTTPClient.h>

// Variables partagées
float lastHumidity = 0;
float lastTemperature = 0;
bool systemActive = true;
volatile bool touchDetected = false;
bool networkAvailable = false;
SystemStats stats = {0, 0, 0, false, false, 0, 0};

DHT dht(DHTPIN, DHTTYPE);

TaskHandle_t taskSensorsHandle = NULL;
TaskHandle_t taskMQTTHandle = NULL;
TaskHandle_t taskWebHandle = NULL;
TaskHandle_t taskSupervisionHandle = NULL;
TaskHandle_t taskEmergencyHandle = NULL;
TaskHandle_t taskNetworkHandle = NULL;
TaskHandle_t taskMonitorHandle = NULL;

QueueHandle_t sensorQueue = NULL;

// ============================================
// ISR
// ============================================
void IRAM_ATTR onTouch() {
  touchDetected = true;
}

// ============================================
// TÂCHE NETWORK
// ============================================
void taskNetwork(void* parameter) {
  Serial.println("[TASK] TaskNetwork démarrée");
  
  for(;;) {
    bool currentStatus = (WiFi.status() == WL_CONNECTED);
    
    if (currentStatus != networkAvailable) {
      networkAvailable = currentStatus;
      
      if (networkAvailable) {
        Serial.println("[NETWORK] ✅ Réseau connecté");
        replayFromFlash();
      } else {
        Serial.println("[NETWORK] ❌ Réseau déconnecté - Mode offline");
      }
    }
    
    vTaskDelay(pdMS_TO_TICKS(NETWORK_CHECK_INTERVAL));
  }
}

// ============================================
// ENVOI VERS INFLUXDB
// ============================================
bool sendToInfluxDB(float humidity, float temperature) {
  if (!networkAvailable) {
    stats.mqttConnected = false;
    return false;
  }
  
  HTTPClient http;
  
  String payload = "sensor_data,location=salon ";
  payload += "humidity=" + String(humidity, 2) + ",";
  payload += "temperature=" + String(temperature, 2);
  
  String url = String(INFLUXDB_URL) + "/api/v2/write?org=" + 
               INFLUXDB_ORG + "&bucket=" + INFLUXDB_BUCKET + "&precision=ns";
  
  http.begin(url);
  http.addHeader("Authorization", "Token " + String(INFLUXDB_TOKEN));
  http.addHeader("Content-Type", "text/plain");
  
  unsigned long startTime = micros();
  int httpCode = http.POST(payload);
  unsigned long latency = micros() - startTime;
  
  http.end();
  
  stats.lastPublishLatencyUs = latency;
  stats.lastPublishTimeMs = millis();
  
  if (httpCode >= 200 && httpCode < 300) {
    stats.mqttConnected = true;
    return true;
  } else {
    stats.mqttConnected = false;
    Serial.print("[INFLUX] Erreur HTTP: ");
    Serial.println(httpCode);
    return false;
  }
}

// ============================================
// SAUVEGARDE SPIFFS
// ============================================
bool saveToFlash(SensorData data) {
  File file = SPIFFS.open(DATA_FILE, FILE_APPEND);
  if (!file) {
    Serial.println("[STORAGE] Erreur ouverture fichier");
    return false;
  }
  
  String line = String(data.humidity, 2) + "," + String(data.temperature, 2) + "\n";
  file.print(line);
  file.close();
  
  Serial.print("[STORAGE] 💾 Sauvegardé : ");
  Serial.println(line);
  return true;
}

// ============================================
// REPLAY DEPUIS SPIFFS
// ============================================
bool replayFromFlash() {
  if (!SPIFFS.exists(DATA_FILE)) {
    Serial.println("[REPLAY] Pas de données à rejouer");
    return true;
  }
  
  File file = SPIFFS.open(DATA_FILE, FILE_READ);
  if (!file) {
    Serial.println("[REPLAY] Erreur lecture fichier");
    return false;
  }
  
  Serial.println("[REPLAY] 🔄 Envoi des données en attente...");
  
  String remainingData = "";
  int sentCount = 0;
  
  while (file.available()) {
    String line = file.readStringUntil('\n');
    if (line.length() == 0) continue;
    
    int comma = line.indexOf(',');
    if (comma > 0) {
      float humidity = line.substring(0, comma).toFloat();
      float temperature = line.substring(comma + 1).toFloat();
      
      if (sendToInfluxDB(humidity, temperature)) {
        sentCount++;
      } else {
        remainingData += line + "\n";
      }
      
      vTaskDelay(pdMS_TO_TICKS(100));
    }
  }
  
  file.close();
  
  if (remainingData.length() > 0) {
    File writeFile = SPIFFS.open(DATA_FILE, FILE_WRITE);
    writeFile.print(remainingData);
    writeFile.close();
  } else {
    SPIFFS.remove(DATA_FILE);
  }
  
  Serial.print("[REPLAY] ✅ ");
  Serial.print(sentCount);
  Serial.println(" mesures envoyées");
  
  return true;
}

// ============================================
// TÂCHE EMERGENCY
// ============================================
void taskEmergency(void* parameter) {
  Serial.println("[TASK] TaskEmergency démarrée");
  
  for(;;) {
    if (touchDetected) {
      Serial.println("[EMERGENCY] >>> INTERRUPTION TACTILE ! <<<");
      touchDetected = false;
      
      for (int i = 0; i < 3; i++) {
        digitalWrite(LED_PIN, HIGH);
        vTaskDelay(pdMS_TO_TICKS(150));
        digitalWrite(LED_PIN, LOW);
        vTaskDelay(pdMS_TO_TICKS(150));
      }
      
      pinMode(DHTPIN, OUTPUT);
      digitalWrite(DHTPIN, LOW);
      systemActive = false;
      Serial.println("[EMERGENCY] Systeme coupe.");
    }
    
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

// ============================================
// TÂCHE SENSORS
// ============================================
void taskSensors(void* parameter) {
  Serial.println("[TASK] TaskSensors démarrée");
  
  TickType_t xLastWakeTime = xTaskGetTickCount();
  
  for(;;) {
    if (!systemActive) {
      vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(1000));
      continue;
    }
    
    float h = dht.readHumidity();
    float t = dht.readTemperature();
    
    if (!isnan(h) && !isnan(t)) {
      lastHumidity = h;
      lastTemperature = t;
      
      Serial.print("[SENSORS] H: "); Serial.print(h);
      Serial.print("%  T: "); Serial.print(t);
      Serial.println("°C");
      
      SensorData data;
      data.humidity = h;
      data.temperature = t;
      
      if (xQueueSend(sensorQueue, &data, 0) != pdPASS) {
        Serial.println("[SENSORS] Queue pleine, message perdu");
      }
    } else {
      Serial.println("[SENSORS] Erreur lecture");
    }
    
    vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(SENSOR_READ_INTERVAL));
  }
}

// ============================================
// TÂCHE MQTT (InfluxDB) - AVEC VALIDATION
// ============================================
void taskMQTT(void* parameter) {
  Serial.println("[TASK] TaskMQTT démarrée");
  
  for(;;) {
    SensorData data;
    
    if (xQueueReceive(sensorQueue, &data, portMAX_DELAY) == pdPASS) {
      Serial.print("[MQTT] Données reçues : H=");
      Serial.print(data.humidity);
      Serial.print("% T=");
      Serial.print(data.temperature);
      Serial.println("°C");
      
      // 🔒 VALIDATION : Refuser les valeurs aberrantes
      if (isnan(data.humidity) || isnan(data.temperature) ||
          data.humidity < HUMIDITY_MIN || data.humidity > HUMIDITY_MAX ||
          data.temperature < TEMPERATURE_MIN || data.temperature > TEMPERATURE_MAX) {
        Serial.println("[MQTT] ❌ Données aberrantes refusées");
        continue;  // On jette la donnée
      }
      
      if (networkAvailable) {
        if (sendToInfluxDB(data.humidity, data.temperature)) {
          Serial.println("[MQTT] ✅ Envoyé vers InfluxDB");
        } else {
          Serial.println("[MQTT] ❌ Échec envoi, sauvegarde locale");
          saveToFlash(data);
        }
      } else {
        Serial.println("[MQTT] 📴 Mode offline - Sauvegarde locale");
        saveToFlash(data);
      }
    }
    
    vTaskDelay(pdMS_TO_TICKS(100));
  }
}

// ============================================
// TÂCHE WEB
// ============================================
void taskWeb(void* parameter) {
  Serial.println("[TASK] TaskWeb démarrée");
  
  for(;;) {
    server.handleClient();
    vTaskDelay(pdMS_TO_TICKS(WEB_SERVER_DELAY));
  }
}

// ============================================
// TÂCHE SUPERVISION
// ============================================
void taskSupervision(void* parameter) {
  Serial.println("[TASK] TaskSupervision démarrée");
  
  for(;;) {
    if (!systemActive) {
      digitalWrite(LED_PIN, LOW);
      vTaskDelay(pdMS_TO_TICKS(1000));
      continue;
    }
    
    if (lastHumidity >= HUMIDITY_THRESHOLD) {
      digitalWrite(LED_PIN, HIGH);
    } else {
      digitalWrite(LED_PIN, LOW);
    }
    
    vTaskDelay(pdMS_TO_TICKS(SUPERVISION_DELAY));
  }
}

// ============================================
// TÂCHE MONITOR (supervision)
// ============================================
void taskMonitor(void* parameter) {
  Serial.println("[TASK] TaskMonitor démarrée");
  
  TickType_t xLastWakeTime = xTaskGetTickCount();
  
  for(;;) {
    // Mettre à jour les stats système
    stats.freeHeap = ESP.getFreeHeap();
    stats.minFreeHeap = ESP.getMinFreeHeap();
    stats.uptimeMs = millis();
    stats.wifiConnected = (WiFi.status() == WL_CONNECTED);
    
    // Log périodique dans le moniteur série (toutes les 10s environ)
    static unsigned long lastLog = 0;
    if (millis() - lastLog >= 10000) {
      lastLog = millis();
      Serial.println("=== STATS SYSTÈME ===");
      Serial.print("  Heap libre      : "); Serial.print(stats.freeHeap); Serial.println(" bytes");
      Serial.print("  Heap min        : "); Serial.print(stats.minFreeHeap); Serial.println(" bytes");
      Serial.print("  Uptime          : "); Serial.print(stats.uptimeMs / 1000); Serial.println(" s");
      Serial.print("  WiFi            : "); Serial.println(stats.wifiConnected ? "✅ OK" : "❌ KO");
      Serial.print("  MQTT (InfluxDB) : "); Serial.println(stats.mqttConnected ? "✅ OK" : "❌ KO");
      Serial.print("  Latence pub     : "); Serial.print(stats.lastPublishLatencyUs / 1000.0); Serial.println(" ms");
      Serial.println("======================");
    }
    
    vTaskDelayUntil(&xLastWakeTime, pdMS_TO_TICKS(MONITOR_INTERVAL));
  }
}