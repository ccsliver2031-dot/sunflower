#ifndef BME280_H
#define BME280_H

#include "stm32l4xx_hal.h"

typedef struct
{
  I2C_HandleTypeDef *hi2c;
  uint8_t address;
  uint8_t chip_id;
  uint16_t dig_T1;
  int16_t dig_T2;
  int16_t dig_T3;
  uint16_t dig_P1;
  int16_t dig_P2;
  int16_t dig_P3;
  int16_t dig_P4;
  int16_t dig_P5;
  int16_t dig_P6;
  int16_t dig_P7;
  int16_t dig_P8;
  int16_t dig_P9;
  uint8_t present;
  int32_t t_fine;
} BME280_HandleTypeDef;

HAL_StatusTypeDef BME280_Init(BME280_HandleTypeDef *dev, I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef BME280_Read(BME280_HandleTypeDef *dev, float *temperature_c, float *pressure_hpa);
uint8_t BME280_GetChipId(BME280_HandleTypeDef *dev);

#endif
