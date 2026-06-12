#include "ap3216c.h"

#define AP3216C_ADDR_WRITE     0x3CU
#define AP3216C_ADDR_READ      0x3DU
#define AP3216C_SCL_PORT       GPIOC
#define AP3216C_SCL_PIN        GPIO_PIN_0
#define AP3216C_SDA_PORT       GPIOC
#define AP3216C_SDA_PIN        GPIO_PIN_1

static void delay_short(void)
{
  volatile uint32_t i = 180;
  while (i-- != 0U)
  {
  }
}

static void scl_write(GPIO_PinState state)
{
  HAL_GPIO_WritePin(AP3216C_SCL_PORT, AP3216C_SCL_PIN, state);
}

static void sda_write(GPIO_PinState state)
{
  HAL_GPIO_WritePin(AP3216C_SDA_PORT, AP3216C_SDA_PIN, state);
}

static GPIO_PinState sda_read(void)
{
  return HAL_GPIO_ReadPin(AP3216C_SDA_PORT, AP3216C_SDA_PIN);
}

static void sda_output(void)
{
  GPIO_InitTypeDef GPIO_InitStruct;

  GPIO_InitStruct.Pin = AP3216C_SDA_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(AP3216C_SDA_PORT, &GPIO_InitStruct);
}

static void sda_input(void)
{
  GPIO_InitTypeDef GPIO_InitStruct;

  GPIO_InitStruct.Pin = AP3216C_SDA_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(AP3216C_SDA_PORT, &GPIO_InitStruct);
}

static void bus_init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct;

  __HAL_RCC_GPIOC_CLK_ENABLE();

  GPIO_InitStruct.Pin = AP3216C_SCL_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(AP3216C_SCL_PORT, &GPIO_InitStruct);

  sda_output();
  scl_write(GPIO_PIN_SET);
  sda_write(GPIO_PIN_SET);
}

static void iic_start(void)
{
  sda_output();
  sda_write(GPIO_PIN_SET);
  scl_write(GPIO_PIN_SET);
  delay_short();
  sda_write(GPIO_PIN_RESET);
  delay_short();
  scl_write(GPIO_PIN_RESET);
}

static void iic_stop(void)
{
  sda_output();
  sda_write(GPIO_PIN_RESET);
  scl_write(GPIO_PIN_SET);
  delay_short();
  sda_write(GPIO_PIN_SET);
  delay_short();
  scl_write(GPIO_PIN_RESET);
}

static uint8_t iic_wait_ack(void)
{
  uint16_t timeout = 0;

  sda_input();
  delay_short();
  scl_write(GPIO_PIN_SET);
  delay_short();

  while (sda_read() == GPIO_PIN_SET)
  {
    timeout++;
    if (timeout > 500U)
    {
      scl_write(GPIO_PIN_RESET);
      iic_stop();
      return 1;
    }
  }

  scl_write(GPIO_PIN_RESET);
  return 0;
}

static void iic_send_byte(uint8_t data)
{
  uint8_t i;

  sda_output();
  scl_write(GPIO_PIN_RESET);
  for (i = 0; i < 8U; i++)
  {
    sda_write((data & 0x80U) != 0U ? GPIO_PIN_SET : GPIO_PIN_RESET);
    data <<= 1;
    delay_short();
    scl_write(GPIO_PIN_SET);
    delay_short();
    scl_write(GPIO_PIN_RESET);
    delay_short();
  }
}

static uint8_t iic_read_byte(uint8_t ack)
{
  uint8_t i;
  uint8_t data = 0;

  sda_input();
  for (i = 0; i < 8U; i++)
  {
    scl_write(GPIO_PIN_RESET);
    delay_short();
    scl_write(GPIO_PIN_SET);
    delay_short();
    data <<= 1;
    if (sda_read() == GPIO_PIN_SET)
    {
      data++;
    }
  }

  scl_write(GPIO_PIN_RESET);
  sda_output();
  sda_write(ack != 0U ? GPIO_PIN_RESET : GPIO_PIN_SET);
  delay_short();
  scl_write(GPIO_PIN_SET);
  delay_short();
  scl_write(GPIO_PIN_RESET);
  sda_write(GPIO_PIN_SET);

  return data;
}

static HAL_StatusTypeDef write_reg(uint8_t reg, uint8_t value)
{
  iic_start();
  iic_send_byte(AP3216C_ADDR_WRITE);
  if (iic_wait_ack() != 0U)
  {
    return HAL_ERROR;
  }
  iic_send_byte(reg);
  if (iic_wait_ack() != 0U)
  {
    return HAL_ERROR;
  }
  iic_send_byte(value);
  if (iic_wait_ack() != 0U)
  {
    return HAL_ERROR;
  }
  iic_stop();

  return HAL_OK;
}

static HAL_StatusTypeDef read_reg(uint8_t reg, uint8_t *value)
{
  iic_start();
  iic_send_byte(AP3216C_ADDR_WRITE);
  if (iic_wait_ack() != 0U)
  {
    return HAL_ERROR;
  }
  iic_send_byte(reg);
  if (iic_wait_ack() != 0U)
  {
    return HAL_ERROR;
  }

  iic_start();
  iic_send_byte(AP3216C_ADDR_READ);
  if (iic_wait_ack() != 0U)
  {
    return HAL_ERROR;
  }
  *value = iic_read_byte(0);
  iic_stop();

  return HAL_OK;
}

HAL_StatusTypeDef AP3216C_Init(AP3216C_HandleTypeDef *dev, I2C_HandleTypeDef *hi2c)
{
  uint8_t config = 0;

  (void)dev;
  (void)hi2c;

  bus_init();
  if (write_reg(0x00U, 0x04U) != HAL_OK)
  {
    return HAL_ERROR;
  }
  HAL_Delay(50);

  if (write_reg(0x00U, 0x03U) != HAL_OK)
  {
    return HAL_ERROR;
  }
  HAL_Delay(150);

  if (read_reg(0x00U, &config) != HAL_OK)
  {
    return HAL_ERROR;
  }

  return (config == 0x03U) ? HAL_OK : HAL_ERROR;
}

HAL_StatusTypeDef AP3216C_ReadLux(AP3216C_HandleTypeDef *dev, float *lux)
{
  uint8_t low;
  uint8_t high;
  uint16_t raw;

  (void)dev;

  if (read_reg(0x0CU, &low) != HAL_OK)
  {
    return HAL_ERROR;
  }
  if (read_reg(0x0DU, &high) != HAL_OK)
  {
    return HAL_ERROR;
  }

  raw = ((uint16_t)high << 8) | low;
  *lux = (float)raw * 0.35f;

  return HAL_OK;
}
