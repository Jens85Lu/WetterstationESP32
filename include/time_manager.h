#pragma once
#include <Arduino.h>
#include "app_data.h"
#include <string>

void time_init();
void time_update();

String getTimestamp(const AppData& app);

bool getTimeInfo(struct tm& timeinfo);


