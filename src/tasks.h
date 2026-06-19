#ifndef TASKS_H
#define TASKS_H

#include <Arduino.h>
#include <FS.h>
#include <SPIFFS.h>

// Structure des statistiques système
struct SystemStats {
  uint32_t freeHeap;
  uint32_t minFreeHeap;
  unsigned long uptimeMs;
  bool wifiConnected;
  bool mqttConnected;        // Dernière publication InfluxDB réussie
  unsigned long lastPublishLatencyUs;  // Latence en microsecondes
  unsigned long lastPublishTimeMs;     // Timestamp dernière publication
};

struct SensorData {
  float humidity;
  float temperature;
};

extern TaskHandle_t taskSensorsHandle;
extern TaskHandle_t taskMQTTHandle;
extern TaskHandle_t taskWebHandle;
extern TaskHandle_t taskSupervisionHandle;
extern TaskHandle_t taskEmergencyHandle;
extern TaskHandle_t taskNetworkHandle;
extern TaskHandle_t taskMonitorHandle;

extern QueueHandle_t sensorQueue;
extern bool networkAvailable;
extern SystemStats stats;

void taskSensors(void* parameter);
void taskMQTT(void* parameter);
void taskWeb(void* parameter);
void taskSupervision(void* parameter);
void taskEmergency(void* parameter);
void taskNetwork(void* parameter);
void taskMonitor(void* parameter);

bool saveToFlash(SensorData data);
bool replayFromFlash();
bool sendToInfluxDB(float humidity, float temperature);

#endif