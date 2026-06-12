#include "bme280.h"

#define BME280_ADDR_LOW       (0x76U << 1)
#define BME280_ADDR_HIGH      (0x77U << 1)
#define BME280_REG_ID         0xD0U
#define BME280_REG_RESET      0xE0U
#define BME280_REG_CTRL_HUM   0xF2U
#define BME280_REG_STATUS     0xF3U
#define BME280_REG_CTRL_MEAS  0xF4U
#define BME280_REG_CONFIG     0xF5U
#define BME280_REG_PRESS_MSB  0xF7U
#define BME280_REG_CALIB00    0x88U

static uint16_t u16_le(const uint8_t *p)
{
  return (uint16_t)p[0] | ((uint16_t)p[1] << 8);
}

static int16_t s16_le(const uint8_t *p)
{
  return (int16_t)u16_le(p);
}

static HAL_StatusTypeDef read_reg(BME280_HandleTypeDef *dev, uint8_t reg, uint8_t *data, uint16_t len)
{
  return HAL_I2C_Mem_Read(dev->hi2c, dev->address, reg, I2C_MEMADD_SIZE_8BIT, data, len, 100);
}

static HAL_StatusTypeDef write_reg(BME280_HandleTypeDef *dev, uint8_t reg, uint8_t value)
{
  return HAL_I2C_Mem_Write(dev->hi2c, dev->address, reg, I2C_MEMADD_SIZE_8BIT, &value, 1, 100);
}

static int32_t compensate_temperature(BME280_HandleTypeDef *dev, int32_t adc_T)
{
  int32_t var1;
  int32_t var2;
  int32_t t;

  var1 = ((((adc_T >> 3) - ((int32_t)dev->dig_T1 << 1))) * (int32_t)dev->dig_T2) >> 11;
  var2 = (((((adc_T >> 4) - (int32_t)dev->dig_T1) * ((adc_T >> 4) - (int32_t)dev->dig_T1)) >> 12) * (int32_t)dev->dig_T3) >> 14;
  dev->t_fine = var1 + var2;
  t = (dev->t_fine * 5 + 128) >> 8;

  return t;
}

static uint32_t compensate_pressure(BME280_HandleTypeDef *dev, int32_t adc_P)
{
  int64_t var1;
  int64_t var2;
  int64_t p;

  var1 = (int64_t)dev->t_fine - 128000;
  var2 = var1 * var1 * (int64_t)dev->dig_P6;
  var2 = var2 + ((var1 * (int64_t)dev->dig_P5) << 17);
  var2 = var2 + (((int64_t)dev->dig_P4) << 35);
  var1 = ((var1 * var1 * (int64_t)dev->dig_P3) >> 8) + ((var1 * (int64_t)dev->dig_P2) << 12);
  var1 = (((((int64_t)1) << 47) + var1)) * (int64_t)dev->dig_P1 >> 33;

  if (var1 == 0)
  {
    return 0;
  }

  p = 1048576 - adc_P;
  p = (((p << 31) - var2) * 3125) / var1;
  var1 = ((int64_t)dev->dig_P9 * (p >> 13) * (p >> 13)) >> 25;
  var2 = ((int64_t)dev->dig_P8 * p) >> 19;
  p = ((p + var1 + var2) >> 8) + (((int64_t)dev->dig_P7) << 4);

  return (uint32_t)p;
}

HAL_StatusTypeDef BME280_Init(BME280_HandleTypeDef *dev, I2C_HandleTypeDef *hi2c)
{
  uint8_t id = 0;
  uint8_t calib[24];

  dev->hi2c = hi2c;
  dev->present = 0;
  dev->chip_id = 0;
  dev->address = BME280_ADDR_LOW;

  if (read_reg(dev, BME280_REG_ID, &id, 1) != HAL_OK || (id != 0x60U && id != 0x58U))
  {
    dev->address = BME280_ADDR_HIGH;
    if (read_reg(dev, BME280_REG_ID, &id, 1) != HAL_OK || (id != 0x60U && id != 0x58U))
    {
      dev->chip_id = id;
      return HAL_ERROR;
    }
  }
  dev->chip_id = id;

  if (write_reg(dev, BME280_REG_RESET, 0xB6U) != HAL_OK)
  {
    return HAL_ERROR;
  }
  HAL_Delay(5);

  if (read_reg(dev, BME280_REG_CALIB00, calib, sizeof(calib)) != HAL_OK)
  {
    return HAL_ERROR;
  }

  dev->dig_T1 = u16_le(&calib[0]);
  dev->dig_T2 = s16_le(&calib[2]);
  dev->dig_T3 = s16_le(&calib[4]);
  dev->dig_P1 = u16_le(&calib[6]);
  dev->dig_P2 = s16_le(&calib[8]);
  dev->dig_P3 = s16_le(&calib[10]);
  dev->dig_P4 = s16_le(&calib[12]);
  dev->dig_P5 = s16_le(&calib[14]);
  dev->dig_P6 = s16_le(&calib[16]);
  dev->dig_P7 = s16_le(&calib[18]);
  dev->dig_P8 = s16_le(&calib[20]);
  dev->dig_P9 = s16_le(&calib[22]);

  if (dev->chip_id == 0x60U && write_reg(dev, BME280_REG_CTRL_HUM, 0x01U) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (write_reg(dev, BME280_REG_CONFIG, 0xA0U) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (write_reg(dev, BME280_REG_CTRL_MEAS, 0x27U) != HAL_OK)
  {
    return HAL_ERROR;
  }

  dev->present = 1;
  return HAL_OK;
}

uint8_t BME280_GetChipId(BME280_HandleTypeDef *dev)
{
  return dev->chip_id;
}

HAL_StatusTypeDef BME280_Read(BME280_HandleTypeDef *dev, float *temperature_c, float *pressure_hpa)
{
  uint8_t data[6];
  int32_t adc_P;
  int32_t adc_T;
  int32_t temp_x100;
  uint32_t pressure_q24_8;

  if (dev->present == 0U)
  {
    return HAL_ERROR;
  }

  if (read_reg(dev, BME280_REG_PRESS_MSB, data, sizeof(data)) != HAL_OK)
  {
    return HAL_ERROR;
  }

  adc_P = ((int32_t)data[0] << 12) | ((int32_t)data[1] << 4) | ((int32_t)data[2] >> 4);
  adc_T = ((int32_t)data[3] << 12) | ((int32_t)data[4] << 4) | ((int32_t)data[5] >> 4);

  temp_x100 = compensate_temperature(dev, adc_T);
  pressure_q24_8 = compensate_pressure(dev, adc_P);

  *temperature_c = (float)temp_x100 / 100.0f;
  *pressure_hpa = ((float)pressure_q24_8 / 256.0f) / 100.0f;

  return HAL_OK;
}
