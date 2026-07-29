#ifndef SENSOR_INPUT_H
#define SENSOR_INPUT_H

#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

void opticalSensorInit(void);
void pressureSensorInit(void);
void forceSensorInit(void);

int opticalSensorRead(void);
typedef struct {
    uint8_t board;
    uint8_t channel;
} OpticalSensorChannelRef;

typedef struct {
    const char *name;
    OpticalSensorChannelRef members[8];
} OpticalSensorGroup;

int opticalSensorReadChannel(uint8_t board, uint8_t channel);
void opticalSensorReadAllStatus(uint8_t status[4][8]);
const char *opticalSensorChannelName(uint8_t board, uint8_t channel);
void opticalSensorReadGroupStatus(const OpticalSensorGroup groups[], uint8_t group_count, uint8_t status_out[]);
int opticalSensorGetSliderPosition(void);
const char *pressureSensorGetStatus(void);
float forceSensorGetFilteredReading(void);
int pressureSensorRead(void);
int forceSensorRead(void);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif // SENSOR_INPUT_H
