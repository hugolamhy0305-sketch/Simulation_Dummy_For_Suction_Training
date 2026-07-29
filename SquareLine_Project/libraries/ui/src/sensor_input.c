#include "sensor_input.h"
#include <Arduino.h>
#include <Wire.h>
#include <SPI.h>
#include <Adafruit_Sensor.h>
#include <Adafruit_ADS7830.h>
#include "Adafruit_BMP5xx.h"
#include "HX711.h"
#include <HardwareSerial.h>

// optical sensor 
static const uint8_t ADS_ADDRS[4] = { 0x48, 0x49, 0x4A, 0x4B };
static Adafruit_ADS7830 ads[4];
static bool ads_initialized = false;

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
    int value = ads[board].readADCsingle(channel);
    return (value < 100) ? 255 : 0;
}

void opticalSensorReadAllStatus(uint8_t status[4][8])
{
    for (uint8_t board = 0; board < 4; board++) {
        for (uint8_t channel = 0; channel < 8; channel++) {
            status[board][channel] = (uint8_t)opticalSensorReadChannel(board, channel);
        }
    }
}

void updateOpticalSensorValues(void)
{
    uint8_t all_status[4][8];
    opticalSensorReadAllStatus(all_status);

    // Map into a flat 32-element array if you want one value per sensor
    uint8_t sensor_value[32];
    for (uint8_t board = 0; board < 4; board++) {
        for (uint8_t channel = 0; channel < 8; channel++) {
            uint8_t status = all_status[board][channel];
            uint8_t index = board * 8 + channel;
            sensor_value[index] = status;
        }
    }

    // Example: use sensor_value[0..31]
    for (uint8_t i = 0; i < 32; i++) {
        if (sensor_value[i] == 255) {
            // sensor i is ON
        } else {
            // sensor i is OFF
        }
    }
}

//////////////////////////////////////////////////////////////////////////////////////

// pressure sensor (BMP5xx)
#define TXD1 17
#define RXD1 16

// Use Serial1 for UART communication
HardwareSerial mySerial(2);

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
        
        if (abs_change_mmhg < 500) {
            pressure_status = "status1";
        }
        elif (500 <= abs_change_mmhg && abs_change_mmhg <= 700) {
            pressure_status = "status2";
        }
        else {
            pressure_status = "status3";
        }
    }
    return pressure_status;
}

///////////////////////////////////////////////////////////////////////////////////

// Force sensors
static const int LOADCELL_DOUT_PIN = 27;
static const int LOADCELL_SCK_PIN = 26;

static HX711 scale;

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
    return (int)filtered_reading;
}
///////////////////////////////////////////////////////////////////////////////////