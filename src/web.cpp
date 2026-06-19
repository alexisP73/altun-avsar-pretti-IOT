#include "web.h"
#include "config.h"
#include "tasks.h"
#include <ArduinoJson.h>

WebServer server(80);

// ============================================
// 🔒 AUTHENTIFICATION HTTP BASIC
// ============================================
bool checkAuthentication() {
  if (!server.authenticate(WEB_USERNAME, WEB_PASSWORD)) {
    server.requestAuthentication();
    Serial.println("[WEB] ❌ Authentification échouée");
    return false;
  }
  return true;
}

// ============================================
// VALIDATION DES DONNÉES CAPTEUR
// ============================================
bool isValidSensorData(float h, float t) {
  if (isnan(h) || isnan(t)) return false;
  if (h < HUMIDITY_MIN || h > HUMIDITY_MAX) return false;
  if (t < TEMPERATURE_MIN || t > TEMPERATURE_MAX) return false;
  return true;
}

// Formatter l'uptime en JJ:HH:MM:SS
String formatUptime(unsigned long ms) {
  unsigned long seconds = ms / 1000;
  unsigned long days = seconds / 86400;
  seconds %= 86400;
  unsigned long hours = seconds / 3600;
  seconds %= 3600;
  unsigned long minutes = seconds / 60;
  seconds %= 60;
  
  String result = "";
  if (days > 0) result += String(days) + "j ";
  result += String(hours) + "h " + String(minutes) + "m " + String(seconds) + "s";
  return result;
}

// ============================================
// PAGE HTML AVEC SUPERVISION
// ============================================
String getPageHTML() {
  String html = "<!DOCTYPE html><html><head>";
  html += "<meta charset='UTF-8'>";
  html += "<meta http-equiv='refresh' content='5'>";
  html += "<title>ESP32</title>";
  html += "<style>";
  html += "body{font-family:Arial;text-align:center;background:#1e1e2e;color:#fff;padding:40px;margin:0}";
  html += "h1{color:#89b4fa;margin-bottom:30px}";
  html += "h2{color:#89b4fa;margin-top:40px}";
  html += ".card{background:#313244;padding:25px;border-radius:15px;display:inline-block;margin:15px;min-width:180px}";
  html += ".value{font-size:42px;font-weight:bold;color:#a6e3a1}";
  html += ".label{font-size:16px;color:#cdd6f4;margin-bottom:10px}";
  html += "button{background:#89b4fa;color:#1e1e2e;border:0;padding:12px 30px;border-radius:8px;font-size:16px;cursor:pointer;margin-top:20px}";
  html += "button:hover{background:#b4befe}";
  html += ".alert{color:#f38ba8}";
  html += ".ok{color:#a6e3a1}";
  html += ".ko{color:#f38ba8}";
  html += "table{margin:20px auto;border-collapse:collapse}";
  html += "td{padding:8px 20px;text-align:left}";
  html += "</style></head><body>";
  
  html += "<h1>🌡️ Station Météo ESP32 🔒</h1>";
  
  if (!systemActive) {
    html += "<div class='card'><h2 class='alert'>⚠️ SYSTÈME ARRÊTÉ</h2>";
    html += "<p>Appuyez sur RESET</p></div>";
  } else {
    // Données capteur
    html += "<div class='card'><div class='label'>Humidité</div>";
    html += "<div class='value'>" + String(lastHumidity, 1) + " %</div></div>";
    
    html += "<div class='card'><div class='label'>Température</div>";
    html += "<div class='value'>" + String(lastTemperature, 1) + " °C</div></div>";
    
    // ⬇️ NOUVEAU : Section Supervision
    html += "<h2>📊 Supervision</h2>";
    html += "<table>";
    html += "<tr><td>Heap libre</td><td><b>" + String(stats.freeHeap) + " bytes</b></td></tr>";
    html += "<tr><td>Heap min</td><td><b>" + String(stats.minFreeHeap) + " bytes</b></td></tr>";
    html += "<tr><td>Uptime</td><td><b>" + formatUptime(stats.uptimeMs) + "</b></td></tr>";
    
    String wifiStatus = stats.wifiConnected ? "✅ Connecté" : "❌ Déconnecté";
    String wifiClass = stats.wifiConnected ? "ok" : "ko";
    html += "<tr><td>WiFi</td><td class='" + wifiClass + "'><b>" + wifiStatus + "</b></td></tr>";
    
    String mqttStatus = stats.mqttConnected ? "✅ OK" : "❌ Erreur";
    String mqttClass = stats.mqttConnected ? "ok" : "ko";
    html += "<tr><td>InfluxDB</td><td class='" + mqttClass + "'><b>" + mqttStatus + "</b></td></tr>";
    
    html += "<tr><td>Latence pub</td><td><b>" + String(stats.lastPublishLatencyUs / 1000.0, 1) + " ms</b></td></tr>";
    html += "</table>";
  }
  
  html += "<br><button onclick='location.reload()'>🔄 Rafraîchir</button>";
  html += "</body></html>";
  return html;
}

// ============================================
// 🔒 ROUTE RACINE (protégée)
// ============================================
void handleRoot() {
  if (!checkAuthentication()) return;
  
  server.sendHeader("Cache-Control", "no-cache, no-store, must-revalidate");
  server.sendHeader("Connection", "close");
  server.send(200, "text/html", getPageHTML());
}

void handleFavicon() {
  server.send(204, "text/plain", "");
}

// ============================================
// 🔒 API REST - Commandes (POST /api/command)
// ============================================
void handleApiCommand() {
  // 1. 🔒 Authentification
  if (!checkAuthentication()) return;
  
  // 2. 🔒 Vérifier méthode HTTP
  if (server.method() != HTTP_POST) {
    server.send(405, "application/json", "{\"error\":\"Method not allowed\"}");
    return;
  }
  
  // 3. 🔒 Récupérer le body
  String body = server.arg("plain");
  if (body.length() == 0) {
    server.send(400, "application/json", "{\"error\":\"Empty body\"}");
    return;
  }
  
  // 4. 🔒 Parser le JSON
  StaticJsonDocument<256> doc;
  DeserializationError error = deserializeJson(doc, body);
  
  if (error) {
    Serial.print("[API] ❌ JSON invalide : ");
    Serial.println(error.c_str());
    server.send(400, "application/json", "{\"error\":\"Invalid JSON\"}");
    return;
  }
  
  // 5. 🔒 Vérifier que "command" existe
  if (!doc.containsKey("command")) {
    server.send(400, "application/json", "{\"error\":\"Missing 'command' field\"}");
    return;
  }
  
  const char* command = doc["command"];
  Serial.print("[API] Commande reçue : ");
  Serial.println(command);
  
  // 6. 🔒 WHITELIST - Seules ces commandes sont acceptées
  if (strcmp(command, CMD_LED_ON) == 0) {
    digitalWrite(LED_PIN, HIGH);
    server.send(200, "application/json", "{\"status\":\"ok\",\"message\":\"LED on\"}");
  } 
  else if (strcmp(command, CMD_LED_OFF) == 0) {
    digitalWrite(LED_PIN, LOW);
    server.send(200, "application/json", "{\"status\":\"ok\",\"message\":\"LED off\"}");
  } 
  else if (strcmp(command, CMD_REBOOT) == 0) {
    server.send(200, "application/json", "{\"status\":\"ok\",\"message\":\"Rebooting...\"}");
    delay(1000);
    ESP.restart();
  } 
  else {
    // 🔒 Commande inconnue → REFUSÉE
    Serial.print("[API] ❌ Commande inconnue : ");
    Serial.println(command);
    server.send(400, "application/json", "{\"error\":\"Unknown command\"}");
  }
}

// ============================================
// 🔒 API REST - Données capteur (GET /api/data)
// ============================================
void handleApiData() {
  // 1. 🔒 Authentification
  if (!checkAuthentication()) return;
  
  // 2. 🔒 Validation des données avant envoi
  if (!isValidSensorData(lastHumidity, lastTemperature)) {
    server.send(500, "application/json", "{\"error\":\"Sensor data invalid\"}");
    return;
  }
  
  // 3. ✅ Données valides → envoi
  String json = "{";
  json += "\"humidity\":" + String(lastHumidity, 2) + ",";
  json += "\"temperature\":" + String(lastTemperature, 2) + ",";
  json += "\"system_active\":" + String(systemActive ? "true" : "false");
  json += "}";
  
  server.send(200, "application/json", json);
}

void handleApiStats() {
  if (!checkAuthentication()) return;
  
String json = "{";
  json += "\"free_heap\":" + String(stats.freeHeap) + ",";
  json += "\"min_free_heap\":" + String(stats.minFreeHeap) + ",";
  json += "\"uptime_ms\":" + String(stats.uptimeMs) + ",";
  json += "\"uptime_formatted\":\"" + formatUptime(stats.uptimeMs) + "\",";
  json += "\"wifi_connected\":" + String(stats.wifiConnected ? "true" : "false") + ",";
  json += "\"mqtt_connected\":" + String(stats.mqttConnected ? "true" : "false") + ",";
  json += "\"last_publish_latency_us\":" + String(stats.lastPublishLatencyUs) + ",";
  json += "\"last_publish_time_ms\":" + String(stats.lastPublishTimeMs);
  json += "}";
  
  server.send(200, "application/json", json);
}