#ifndef AHT10_H
#define AHT10_H

#include "stm32l4xx_hal.h"

typedef struct
{
  I2C_HandleTypeDef *hi2c;
} AHT10_HandleTypeDef;

HAL_StatusTypeDef AHT10_Init(AHT10_HandleTypeDef *dev, I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef AHT10_Read(AHT10_HandleTypeDef *dev, float *temperature_c, float *humidity_percent);

#endif
