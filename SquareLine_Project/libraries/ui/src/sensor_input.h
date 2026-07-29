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
int opticalSensorReadChannel(uint8_t board, uint8_t channel);
void opticalSensorReadAllStatus(uint8_t status[4][8]);
int pressureSensorRead(void);
int forceSensorRead(void);

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif // SENSOR_INPUT_H
