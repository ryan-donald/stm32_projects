#ifndef ISM330_H
#define ISM330_H

#include <stdint.h>
#include "bsp.h"
#include "spi.h"

#define ISM330_SAMPLE_SIZE 14           // raw temp, gyro, accel registers [bytes]
#define ISM330_ACCEL_UG    244          // accel sensitivity at +-8 g [ug/LSB]
#define ISM330_GYRO_UDPS   8750         // gyro sensitivity at +-250 dps [udps/LSB]
#define ISM330_TEMP_LSB    256          // temperature sensitivity [LSB/degC]
#define ISM330_TEMP_ZERO   25           // temperature at 0 LSB [degC]

// fixed per sensor
typedef struct
{
    spi_t *spi;
    IRQn_Type irq;                      // EXTI interrupt the board routes INT1 to

    uint8_t *sample;                    // ISM330_SAMPLE_SIZE bytes
} ism330_config_t;

// runtime state of one sensor
typedef struct
{
    const ism330_config_t *config;

    int32_t temp_sum;
    int32_t gyro_sum[3];
    int32_t accel_sum[3];
    uint32_t sample_count;
} ism330_t;


void ism330_init(ism330_t *imu);
void ism330_read(ism330_t *imu, int16_t *temp, int16_t *gyro, int16_t *accel);
void ism330_irq_init(ism330_t *imu);
void ism330_irq(ism330_t *imu);
uint32_t ism330_read_irq(ism330_t *imu, int16_t *temp, int16_t *gyro, int16_t *accel);

#endif
