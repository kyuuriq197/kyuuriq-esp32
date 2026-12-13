#pragma once

#include <Arduino.h>
#include <WebServer.h>

// Four independent LED channels (active HIGH).
void ledsBegin();

void ledsSet(uint8_t index, bool on, bool persist = true);
void ledsSetAll(bool on, bool persist = true);
void ledsToggle(uint8_t index);
bool ledsGet(uint8_t index);

String ledsStateJson();
void ledsWebBegin(WebServer& server);
