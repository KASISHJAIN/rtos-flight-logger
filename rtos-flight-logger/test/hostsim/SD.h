#pragma once
#include <Arduino.h>
#define FILE_WRITE 1
#define FILE_READ  0
class File {
public:
    operator bool() const { return true; }
    size_t write(const uint8_t*, size_t) { return 0; }
    void   println(const char*) {}
    void   flush() {}
    void   close() {}
    int    read() { return -1; }
    int    available() { return 0; }
    uint32_t size() { return 0; }
};
class SDClass {
public:
    bool begin(int) { return true; }
    bool exists(const char*) { return false; }
    bool remove(const char*) { return true; }
    File open(const char*, int = FILE_READ) { return File(); }
};
extern SDClass SD;
