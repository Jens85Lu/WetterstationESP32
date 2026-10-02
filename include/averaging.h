#pragma once
#include "app_data.h"

void history_init();
void oled_history_update();
void updateMinMax();
bool mean_update(AppData& app);
void determineWeatherTendency();
