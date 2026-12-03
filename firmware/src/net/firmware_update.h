#pragma once

#include <Arduino.h>

enum class FirmwareJob { Check, Install };

void firmwareUpdateSetup();
void firmwareUpdateLoop();
void firmwareUpdateStatus(String &json);
bool firmwareUpdateStart(FirmwareJob job, const String &version, String &message);
bool firmwareUpdateSetAutomatic(bool enabled, String &message);
void firmwareUpdateClearAutomatic();
