#pragma once
#include <stdint.h>

// Where log records go: the SD card (sink_sd.cpp) or the console
// (sink_serial.cpp), selected by LOG_SINK in config.h.
//
// The serial sink is not a toy. Serial.write blocks once the UART buffer
// fills, which makes it a real stand-in for a slow SD write -- so the whole
// experiment, including the preemption it is meant to demonstrate, runs on a
// bare board with no card in it.
bool        sink_begin();
const char* sink_name();
void        sink_write(const char* buf, uint32_t len);
void        sink_flush();
