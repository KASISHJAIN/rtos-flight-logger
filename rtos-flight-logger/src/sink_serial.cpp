#include "config.h"
#if LOG_SINK == LOG_SINK_SERIAL

#include "sink.h"
#include "log.h"

bool sink_begin() {
    log_raw(CSV_HEADER "\n", sizeof(CSV_HEADER));
    return true;
}

const char* sink_name() { return "serial"; }
void sink_write(const char* buf, uint32_t len) { log_raw(buf, len); }
void sink_flush() { /* the UART drains on its own; nothing to commit */ }

#endif
