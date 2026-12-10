#pragma once
class TwoWire {
public:
    void begin() {}
    void beginTransmission(unsigned char) {}
    unsigned char endTransmission() { return 0; }
    void write(unsigned char) {}
    int  requestFrom(int, int) { return 1; }
    int  read() { return 0x58; }
};
extern TwoWire Wire;
