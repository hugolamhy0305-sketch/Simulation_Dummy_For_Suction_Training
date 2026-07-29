#include "sensor_input.h"
//#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_ADS7830.h>
#include "Adafruit_BMP5xx.h"
#include "HX711.h"

// optical sensor 
#define OPTICAL_SENSOR_TEST_MODE 1

static const uint8_t ADS_ADDRS[4] = { 0x48, 0x49, 0x4A, 0x4B };
static Adafruit_ADS7830 ads[4];
static bool ads_initialized = false;
static const uint8_t optical_test_status[4][8] = {
    {255, 255, 255, 255, 255, 255, 255, 255},
    {151, 255, 255, 255, 255, 252, 239, 234},
    {132, 147, 2, 50, 86, 1, 49, 88},
    {255, 255, 255, 255, 255, 255, 254, 246}
};

static void initAds(void)
{
    if (ads_initialized) return;

    Wire.begin();

    for (uint8_t i = 0; i < 4; i++) {
        if (!ads[i].begin(ADS_ADDRS[i])) {
            Serial.printf("Failed to find ADS7830 at 0x%02X\n", ADS_ADDRS[i]);
        }
    }

    ads_initialized = true;
}

void opticalSensorInit(void)
{
    initAds();
}

int opticalSensorRead(void)
{
    return opticalSensorReadChannel(0, 0); // default board0 channel0
}

int opticalSensorReadChannel(uint8_t board, uint8_t channel)
{
    if (board >= 4 || channel >= 8) return 0;
    if (!ads_initialized) {
        initAds();
    }
    int value = ads[board].readADCsingle(channel);
    return (value < 200) ? 255 : 0;
}

void opticalSensorReadAllStatus(uint8_t status[4][8])
{
#if OPTICAL_SENSOR_TEST_MODE
    for (uint8_t board = 0; board < 4; board++) {
        for (uint8_t channel = 0; channel < 8; channel++) {
            status[board][channel] = optical_test_status[board][channel];
        }
    }
    return;
#else
    for (uint8_t board = 0; board < 4; board++) {
        for (uint8_t channel = 0; channel < 8; channel++) {
            if (!ads_initialized) {
                initAds();
            }
            if (board < 4 && channel < 8) {
                uint8_t value = (uint8_t)ads[board].readADCsingle(channel);
                status[board][channel] = (value < 200) ? 255 : 0;
            }
        }
    }
#endif
}

static const char *optical_channel_names[4][8] = {
    {"A0", "A1", "A2", "A3", "A4", "A5", "A6", "A7"},
    {"B0", "B1", "B2", "B3", "B4", "B5", "B6", "B7"},
    {"C0", "C1", "C2", "C3", "C4", "C5", "C6", "C7"},
    {"D0", "D1", "D2", "D3", "D4", "D5", "D6", "D7"}
};

const char *opticalSensorChannelName(uint8_t board, uint8_t channel)
{
    if (board >= 4 || channel >= 8) {
        return NULL;
    }
    return optical_channel_names[board][channel];
}

void opticalSensorReadGroupStatus(const OpticalSensorGroup groups[], uint8_t group_count, uint8_t status_out[])
{
    uint8_t all_status[4][8];
    opticalSensorReadAllStatus(all_status);

    for (uint8_t group = 0; group < group_count; group++) {
        uint8_t active = 0;
        for (uint8_t member = 0; member < 8; member++) {
            uint8_t board = groups[group].members[member].board;
            uint8_t channel = groups[group].members[member].channel;
            if (board >= 4 || channel >= 8) {
                continue;
            }
            if (all_status[board][channel] == 255) {
                active = 255;
                break;
            }
        }
        status_out[group] = active;
    }
}

static const OpticalSensorGroup output_groups[10] = {
    { "Output 1", { {2,0}, {2,1} } },  //N1, N2
    { "Output 2", { {2,6}, {2,7} } },  //P1, P2
    { "Output 3", { {1,3}, {3,3} } },  //U1, D1
    { "Output 4", { {2,2}, {0,5} } },  //U2, D2
    { "Output 5", { {1,2}, {3,2} } },  //U3, D3
    { "Output 6", { {2,3}, {0,4} } },   //U4, D4
    { "Output 7", { {1,1}, {3,1} } },   //U5, D5
    { "Output 8", { {2,4}, {0,3} } },   //U6, D6
    { "Output 9", { {1,0}, {3,0} } },   //U7, D7
    { "Output 10", { {2,5}, {0,2} } }   //U8, D8
};

int opticalSensorGetSliderPosition(void)
{
    uint8_t status[10];
    opticalSensorReadGroupStatus(output_groups, 10, status);

    // Find highest-index active group (furthest). Return 0 if none.
    for (int i = 9; i >= 0; --i) {
        if (status[i] == 255) return i + 1; // map 0..9 -> 1..10
    }
    return 0;
}

//void updateOpticalSensorValues(void)
//{
//    uint8_t status[10];
//    opticalSensorReadGroupStatus(output_groups, 10, status);
//
//    for (uint8_t i = 0; i < 10; i++) {
//        if (status[i] == 255) {
//           // status[i] is ON
//        } else {
//            // status[i] is OFF
//        }
//    }
//}

#//////////////////////////////////////////////////////////////////////////////////////

// pressure sensor (BMP5xx)
#define TXD1 17
#define RXD1 16
#define SEALEVELPRESSURE_HPA (1013.25)

// Use Serial1 for UART communication
HardwareSerial mySerial(2);

static bool bmp_initialized = false;
static char pressure_status_buf[16] = "status0";

void pressureSensorInit(void)
{
    mySerial.begin(9600, SERIAL_8N1, RXD1, TXD1);
    bmp_initialized = true;
}

int pressureSensorRead(void)
{
    if (!bmp_initialized) {
        return 0;
    }

    if (mySerial.available()) {
        String data = mySerial.readStringUntil('\n');
        float value = data.toFloat();  // convert back to float
        float pressure_hpa = value; // Pressure in hPa
        float pressure_mmhg = pressure_hpa / 1.33322; // Convert hPa to mmHg
        float sea_level_mmhg = SEALEVELPRESSURE_HPA / 1.33322; // Convert sea level pressure to mmHg

        float delta_mmhg = pressure_mmhg - sea_level_mmhg; // negative = below sea level pressure
        if (delta_mmhg > 0.0f) {
            delta_mmhg = 0.0f; // above sea level pressure, return 0
        }
        int abs_change_mmhg = (int)(delta_mmhg < 0.0f ? -delta_mmhg : delta_mmhg);

        const char *status_str;
        if (abs_change_mmhg < 500) {
            status_str = "status1";
        } else if (abs_change_mmhg <= 700) {
            status_str = "status2";
        } else {
            status_str = "status3";
        }
        strncpy(pressure_status_buf, status_str, sizeof(pressure_status_buf));
        pressure_status_buf[sizeof(pressure_status_buf)-1] = '\0';

        return abs_change_mmhg;
    }
    return 0;
}

const char *pressureSensorGetStatus(void)
{
    return pressure_status_buf;
}

///////////////////////////////////////////////////////////////////////////////////

// Force sensors
static const int LOADCELL_DOUT_PIN = 27;
static const int LOADCELL_SCK_PIN = 26;

static HX711 scale;
static float last_filtered_force_reading = 0.0f;

void forceSensorInit(void)
{
    scale.begin(LOADCELL_DOUT_PIN, LOADCELL_SCK_PIN);
}

int forceSensorRead(void)
{
    if (!scale.is_ready()) {
        return 0;
    }

    float reading = scale.read();
    float filtered_reading = reading / 1000 - 607;
    last_filtered_force_reading = filtered_reading;
    return (int)filtered_reading;
}

float forceSensorGetFilteredReading(void)
{
    return last_filtered_force_reading;
}
///////////////////////////////////////////////////////////////////////////////////