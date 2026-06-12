#ifndef AP3216C_H
#define AP3216C_H

#include "stm32l4xx_hal.h"

typedef struct
{
  I2C_HandleTypeDef *hi2c;
} AP3216C_HandleTypeDef;

HAL_StatusTypeDef AP3216C_Init(AP3216C_HandleTypeDef *dev, I2C_HandleTypeDef *hi2c);
HAL_StatusTypeDef AP3216C_ReadLux(AP3216C_HandleTypeDef *dev, float *lux);

#endif
