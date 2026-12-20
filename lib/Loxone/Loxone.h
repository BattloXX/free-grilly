#pragma once
#include "FlatState.h"
Snapshot build_snapshot();
void integration_tick();
void request_remote_power_off();
bool remote_power_off_requested();
void announce_offline();
bool integration_stopping();
