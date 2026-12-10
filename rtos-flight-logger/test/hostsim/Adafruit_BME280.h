#pragma once
class Adafruit_BME280 {
public:
    enum sensor_mode { MODE_NORMAL };
    enum sensor_sampling { SAMPLING_NONE, SAMPLING_X2, SAMPLING_X16 };
    enum sensor_filter { FILTER_X2 };
    enum standby_duration { STANDBY_MS_0_5 };
    bool  begin(int) { return true; }
    void  setSampling(sensor_mode, sensor_sampling, sensor_sampling,
                      sensor_sampling, sensor_filter, standby_duration) {}
    float readPressure() { return 101325.0f; }
    float readTemperature() { return 20.0f; }
};
