#include "config.h"
#if LOG_SINK == LOG_SINK_SD

#include "sink.h"
#include "log.h"
#include <SPI.h>
#include <SD.h>

static File s_file;
static char s_name[24];

bool sink_begin() {
    if (!SD.begin(PIN_SD_CS)) return false;
    // A fresh file per boot: an A/B run must never append onto the last one.
    for (int i = 0; i < 1000; i++) {
        s_name[0] = 0;
        char* p = s_name;
        *p++ = '/';
        const char* tag = BUILD_TAG;
        while (*tag) *p++ = *tag++;
        *p++ = '_';
        *p++ = (char)('0' + (i / 100) % 10);
        *p++ = (char)('0' + (i / 10) % 10);
        *p++ = (char)('0' + i % 10);
        const char* ext = ".csv";
        while (*ext) *p++ = *ext++;
        *p = 0;
        if (!SD.exists(s_name)) break;
    }
    s_file = SD.open(s_name, FILE_WRITE);
    if (!s_file) return false;
    s_file.println(CSV_HEADER);
    s_file.flush();
    return true;
}

const char* sink_name() { return s_name; }
void sink_write(const char* buf, uint32_t len) { s_file.write((const uint8_t*)buf, len); }
void sink_flush() { s_file.flush(); }

#endif
