#pragma once

#include "app_data.h"
#include <Arduino.h>
#include <ArduinoJson.h>
#include "time_manager.h"
#include <functional>


void sd_init();

void sd_saveData(
    const AppData& app,
    float meanTemp,
    float meanHumidity,
    float meanPressure
);

bool sd_isReady();
bool sd_wasRecentlyWritten();

String sd_getFilePath(const String& timestamp);

String sd_getFirstTimestamp();
String sd_getLastTimestamp();

String sd_getSyncInfo();

void sd_readHistoryMQTT(JsonObject& interval);

void sd_readHistory(
    String from,
    String to,
    std::function<void(const String&)> sendChunk);
    

