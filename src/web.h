#ifndef WEB_H
#define WEB_H

#include <Arduino.h>
#include <WebServer.h>

extern WebServer server;
extern float lastHumidity;
extern float lastTemperature;
extern bool systemActive;

void handleRoot();
void handleFavicon();
void handleApiCommand();
void handleApiData();
void handleApiStats();
String getPageHTML();
bool checkAuthentication();

#endif