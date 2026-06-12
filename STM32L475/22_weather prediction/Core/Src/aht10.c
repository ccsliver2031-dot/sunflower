#include "aht10.h"

#define AHT10_ADDR_WRITE     0x70U
#define AHT10_ADDR_READ      0x71U
#define AHT10_SCL_PORT       GPIOD
#define AHT10_SCL_PIN        GPIO_PIN_6
#define AHT10_SDA_PORT       GPIOC
#define AHT10_SDA_PIN        GPIO_PIN_1

static void delay_short(void)
{
  volatile uint32_t i = 180;
  while (i-- != 0U)
  {
  }
}

static void scl_write(GPIO_PinState state)
{
  HAL_GPIO_WritePin(AHT10_SCL_PORT, AHT10_SCL_PIN, state);
}

static void sda_write(GPIO_PinState state)
{
  HAL_GPIO_WritePin(AHT10_SDA_PORT, AHT10_SDA_PIN, state);
}

static GPIO_PinState sda_read(void)
{
  return HAL_GPIO_ReadPin(AHT10_SDA_PORT, AHT10_SDA_PIN);
}

static void sda_output(void)
{
  GPIO_InitTypeDef GPIO_InitStruct;

  GPIO_InitStruct.Pin = AHT10_SDA_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(AHT10_SDA_PORT, &GPIO_InitStruct);
}

static void sda_input(void)
{
  GPIO_InitTypeDef GPIO_InitStruct;

  GPIO_InitStruct.Pin = AHT10_SDA_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_INPUT;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(AHT10_SDA_PORT, &GPIO_InitStruct);
}

static void bus_init(void)
{
  GPIO_InitTypeDef GPIO_InitStruct;

  __HAL_RCC_GPIOC_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();

  GPIO_InitStruct.Pin = AHT10_SCL_PIN;
  GPIO_InitStruct.Mode = GPIO_MODE_OUTPUT_OD;
  GPIO_InitStruct.Pull = GPIO_PULLUP;
  GPIO_InitStruct.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(AHT10_SCL_PORT, &GPIO_InitStruct);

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
  scl_write(GPIO_PIN_RESET);
  sda_write(GPIO_PIN_RESET);
  delay_short();
  scl_write(GPIO_PIN_SET);
  delay_short();
  sda_write(GPIO_PIN_SET);
  delay_short();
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

static HAL_StatusTypeDef write_command(uint8_t cmd, const uint8_t *data, uint8_t len)
{
  uint8_t i;

  iic_start();
  iic_send_byte(AHT10_ADDR_WRITE);
  if (iic_wait_ack() != 0U)
  {
    return HAL_ERROR;
  }

  iic_send_byte(cmd);
  if (iic_wait_ack() != 0U)
  {
    return HAL_ERROR;
  }

  for (i = 0; i < len; i++)
  {
    iic_send_byte(data[i]);
    if (iic_wait_ack() != 0U)
    {
      return HAL_ERROR;
    }
  }

  iic_stop();
  return HAL_OK;
}

static HAL_StatusTypeDef read_data(uint8_t *data, uint8_t len)
{
  uint8_t i;

  iic_start();
  iic_send_byte(AHT10_ADDR_READ);
  if (iic_wait_ack() != 0U)
  {
    return HAL_ERROR;
  }

  for (i = 0; i < len; i++)
  {
    data[i] = iic_read_byte(i < (uint8_t)(len - 1U));
  }

  iic_stop();
  return HAL_OK;
}

HAL_StatusTypeDef AHT10_Init(AHT10_HandleTypeDef *dev, I2C_HandleTypeDef *hi2c)
{
  uint8_t init_data[2];
  uint8_t status;

  (void)dev;
  (void)hi2c;

  bus_init();
  HAL_Delay(50);

  init_data[0] = 0x00;
  init_data[1] = 0x00;
  (void)write_command(0xA8U, init_data, 2);
  HAL_Delay(20);

  init_data[0] = 0x08;
  init_data[1] = 0x00;
  if (write_command(0xE1U, init_data, 2) != HAL_OK)
  {
    return HAL_ERROR;
  }
  HAL_Delay(200);

  iic_start();
  iic_send_byte(AHT10_ADDR_READ);
  if (iic_wait_ack() != 0U)
  {
    return HAL_ERROR;
  }
  status = iic_read_byte(0);
  iic_stop();

  return ((status & 0x08U) != 0U) ? HAL_OK : HAL_ERROR;
}

HAL_StatusTypeDef AHT10_Read(AHT10_HandleTypeDef *dev, float *temperature_c, float *humidity_percent)
{
  uint8_t cmd[2] = {0x33U, 0x00U};
  uint8_t data[6];
  uint32_t raw_humidity;
  uint32_t raw_temperature;

  (void)dev;

  if (write_command(0xACU, cmd, 2) != HAL_OK)
  {
    return HAL_ERROR;
  }

  HAL_Delay(100);

  if (read_data(data, sizeof(data)) != HAL_OK)
  {
    return HAL_ERROR;
  }

  raw_humidity = ((uint32_t)data[1] << 12) | ((uint32_t)data[2] << 4) | ((uint32_t)data[3] >> 4);
  raw_temperature = (((uint32_t)data[3] & 0x0FU) << 16) | ((uint32_t)data[4] << 8) | data[5];

  *humidity_percent = ((float)raw_humidity * 100.0f) / 1048576.0f;
  *temperature_c = (((float)raw_temperature * 200.0f) / 1048576.0f) - 50.0f;

  return HAL_OK;
}
