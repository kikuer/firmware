#include "lcd.h"
#include "stm32f4xx_hal.h"
#include <stddef.h>

/*
 * STM32F407 FSMC Bank1 NOR/SRAM4:
 *   NE4 base address: 0x6C000000
 *   LCD RS/DC is connected to FSMC_A6.
 * With a 16-bit FSMC data bus, external A6 corresponds to CPU address bit 7.
 * Command address keeps A6 low; data address sets A6 high.
 */
#define LCD_REG_ADDR  ((uint32_t)0x6C000000U)
#define LCD_DATA_ADDR ((uint32_t)0x6C000080U)

#define LCD_REG  (*(__IO uint16_t *)LCD_REG_ADDR)
#define LCD_RAM  (*(__IO uint16_t *)LCD_DATA_ADDR)

LCD_DeviceTypeDef lcddev = {
    .id = 0,
    .width = 320,
    .height = 240,
    .direction = LCD_DIR_LANDSCAPE,
};
volatile uint16_t lcd_id_d3, lcd_id_04;

typedef struct
{
  char ch;
  uint8_t row[7];
} LCD_Font5x7;

static const LCD_Font5x7 lcd_font5x7[] = {
    {' ', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}},
    {'!', {0x04, 0x04, 0x04, 0x04, 0x04, 0x00, 0x04}},
    {'%', {0x19, 0x19, 0x02, 0x04, 0x08, 0x13, 0x13}},
    {'.', {0x00, 0x00, 0x00, 0x00, 0x00, 0x06, 0x06}},
    {':', {0x00, 0x06, 0x06, 0x00, 0x06, 0x06, 0x00}},
    {'-', {0x00, 0x00, 0x00, 0x1F, 0x00, 0x00, 0x00}},
    {'_', {0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x1F}},
    {'/', {0x01, 0x02, 0x02, 0x04, 0x08, 0x08, 0x10}},
    {'0', {0x0E, 0x11, 0x13, 0x15, 0x19, 0x11, 0x0E}},
    {'1', {0x04, 0x0C, 0x14, 0x04, 0x04, 0x04, 0x1F}},
    {'2', {0x0E, 0x11, 0x01, 0x02, 0x04, 0x08, 0x1F}},
    {'3', {0x1E, 0x01, 0x01, 0x0E, 0x01, 0x01, 0x1E}},
    {'4', {0x02, 0x06, 0x0A, 0x12, 0x1F, 0x02, 0x02}},
    {'5', {0x1F, 0x10, 0x10, 0x1E, 0x01, 0x01, 0x1E}},
    {'6', {0x06, 0x08, 0x10, 0x1E, 0x11, 0x11, 0x0E}},
    {'7', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x08, 0x08}},
    {'8', {0x0E, 0x11, 0x11, 0x0E, 0x11, 0x11, 0x0E}},
    {'9', {0x0E, 0x11, 0x11, 0x0F, 0x01, 0x02, 0x0C}},
    {'A', {0x0E, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'B', {0x1E, 0x11, 0x11, 0x1E, 0x11, 0x11, 0x1E}},
    {'C', {0x0E, 0x11, 0x10, 0x10, 0x10, 0x11, 0x0E}},
    {'D', {0x1E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x1E}},
    {'E', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x1F}},
    {'F', {0x1F, 0x10, 0x10, 0x1E, 0x10, 0x10, 0x10}},
    {'G', {0x0E, 0x11, 0x10, 0x17, 0x11, 0x11, 0x0F}},
    {'H', {0x11, 0x11, 0x11, 0x1F, 0x11, 0x11, 0x11}},
    {'I', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x1F}},
    {'J', {0x01, 0x01, 0x01, 0x01, 0x11, 0x11, 0x0E}},
    {'K', {0x11, 0x12, 0x14, 0x18, 0x14, 0x12, 0x11}},
    {'L', {0x10, 0x10, 0x10, 0x10, 0x10, 0x10, 0x1F}},
    {'M', {0x11, 0x1B, 0x15, 0x15, 0x11, 0x11, 0x11}},
    {'N', {0x11, 0x19, 0x15, 0x13, 0x11, 0x11, 0x11}},
    {'O', {0x0E, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'P', {0x1E, 0x11, 0x11, 0x1E, 0x10, 0x10, 0x10}},
    {'Q', {0x0E, 0x11, 0x11, 0x11, 0x15, 0x12, 0x0D}},
    {'R', {0x1E, 0x11, 0x11, 0x1E, 0x14, 0x12, 0x11}},
    {'S', {0x0F, 0x10, 0x10, 0x0E, 0x01, 0x01, 0x1E}},
    {'T', {0x1F, 0x04, 0x04, 0x04, 0x04, 0x04, 0x04}},
    {'U', {0x11, 0x11, 0x11, 0x11, 0x11, 0x11, 0x0E}},
    {'V', {0x11, 0x11, 0x11, 0x11, 0x11, 0x0A, 0x04}},
    {'W', {0x11, 0x11, 0x11, 0x15, 0x15, 0x15, 0x0A}},
    {'X', {0x11, 0x11, 0x0A, 0x04, 0x0A, 0x11, 0x11}},
    {'Y', {0x11, 0x11, 0x0A, 0x04, 0x04, 0x04, 0x04}},
    {'Z', {0x1F, 0x01, 0x02, 0x04, 0x08, 0x10, 0x1F}},
};

static void LCD_WriteCommand(uint16_t command);
static void LCD_WriteData(uint16_t data);
static uint16_t LCD_ReadData(void);
static void LCD_WriteReg(uint16_t reg, uint16_t data);
static void LCD_WriteDataRepeat(uint16_t color, uint32_t count);
static void LCD_WriteAddressRange(uint16_t command, uint16_t start, uint16_t end);
static const uint8_t *LCD_GetGlyph(char ch);
static void LCD_InitILI9341(void);
static void LCD_InitST7789(void);

static void LCD_BusInit(void)
{
  GPIO_InitTypeDef gpio = {0};
  __HAL_RCC_GPIOB_CLK_ENABLE();
  __HAL_RCC_GPIOD_CLK_ENABLE();
  __HAL_RCC_GPIOE_CLK_ENABLE();
  __HAL_RCC_GPIOF_CLK_ENABLE();
  __HAL_RCC_GPIOG_CLK_ENABLE();
  __HAL_RCC_FSMC_CLK_ENABLE();
  HAL_GPIO_WritePin(GPIOB, GPIO_PIN_15, GPIO_PIN_RESET);
  gpio.Pin = GPIO_PIN_15; gpio.Mode = GPIO_MODE_OUTPUT_PP;
  gpio.Pull = GPIO_NOPULL; gpio.Speed = GPIO_SPEED_FREQ_HIGH;
  HAL_GPIO_Init(GPIOB, &gpio);
  gpio.Mode = GPIO_MODE_AF_PP; gpio.Pull = GPIO_PULLUP;
  gpio.Speed = GPIO_SPEED_FREQ_VERY_HIGH; gpio.Alternate = GPIO_AF12_FSMC;
  gpio.Pin = GPIO_PIN_0 | GPIO_PIN_1 | GPIO_PIN_4 | GPIO_PIN_5 | GPIO_PIN_8 |
             GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOD, &gpio);
  gpio.Pin = GPIO_PIN_7 | GPIO_PIN_8 | GPIO_PIN_9 | GPIO_PIN_10 | GPIO_PIN_11 |
             GPIO_PIN_12 | GPIO_PIN_13 | GPIO_PIN_14 | GPIO_PIN_15;
  HAL_GPIO_Init(GPIOE, &gpio);
  gpio.Pin = GPIO_PIN_12; HAL_GPIO_Init(GPIOF, &gpio); /* A6 */
  gpio.Pin = GPIO_PIN_12; HAL_GPIO_Init(GPIOG, &gpio); /* NE4 */
  /* Bank 4, 16-bit SRAM, separate address/data, asynchronous mode A.
     Conservative read/write timing at this project's 16 MHz HCLK. */
  FSMC_Bank1->BTCR[6] = 0U;
  FSMC_Bank1->BTCR[7] = (15U << 8) | 5U;
  FSMC_Bank1->BTCR[6] = FSMC_BCR4_MWID_0 | FSMC_BCR4_WREN | FSMC_BCR4_MBKEN;
  __DSB();
}

static void LCD_WriteCommand(uint16_t command)
{
  LCD_REG = command;
}

static void LCD_WriteData(uint16_t data)
{
  LCD_RAM = data;
}

static uint16_t LCD_ReadData(void)
{
  return LCD_RAM;
}

static void LCD_WriteReg(uint16_t reg, uint16_t data)
{
  LCD_WriteCommand(reg);
  LCD_WriteData(data);
}

static void LCD_WriteDataRepeat(uint16_t color, uint32_t count)
{
  while (count-- > 0U)
  {
    LCD_WriteData(color);
  }
}

static void LCD_WriteAddressRange(uint16_t command, uint16_t start, uint16_t end)
{
  LCD_WriteCommand(command);
  LCD_WriteData((uint16_t)(start >> 8));
  LCD_WriteData((uint16_t)(start & 0x00FFU));
  LCD_WriteData((uint16_t)(end >> 8));
  LCD_WriteData((uint16_t)(end & 0x00FFU));
}

static const uint8_t *LCD_GetGlyph(char ch)
{
  static const uint8_t unknown[7] = {0x0E, 0x11, 0x01, 0x02, 0x04, 0x00, 0x04};

  if ((ch >= 'a') && (ch <= 'z'))
  {
    ch = (char)(ch - 'a' + 'A');
  }

  for (uint32_t i = 0U; i < (sizeof(lcd_font5x7) / sizeof(lcd_font5x7[0])); i++)
  {
    if (lcd_font5x7[i].ch == ch)
    {
      return lcd_font5x7[i].row;
    }
  }

  return unknown;
}

void LCD_Backlight(uint8_t on)
{
  HAL_GPIO_WritePin(GPIOB,
                    GPIO_PIN_15,
                    (on != 0U) ? GPIO_PIN_SET : GPIO_PIN_RESET);
}

uint16_t LCD_ReadID(void)
{
  uint16_t id;
  uint16_t b2;
  uint16_t b3;

  LCD_WriteCommand(0xD3U);
  (void)LCD_ReadData();
  (void)LCD_ReadData();
  b2 = LCD_ReadData() & 0x00FFU;
  b3 = LCD_ReadData() & 0x00FFU;
  id = (uint16_t)((b2 << 8) | b3);

  lcd_id_d3 = id;
  if (id == 0x9341U)
  {
    return id;
  }

  LCD_WriteCommand(0x04U);
  (void)LCD_ReadData();
  (void)LCD_ReadData();
  b2 = LCD_ReadData() & 0x00FFU;
  b3 = LCD_ReadData() & 0x00FFU;
  id = (uint16_t)((b2 << 8) | b3);
  lcd_id_04 = id;
  return id == 0x8552U ? 0x7789U : id;
}

int LCD_Init(void)
{
  LCD_BusInit();
  HAL_Delay(50);

  lcddev.id = LCD_ReadID();
  if (lcddev.id == 0x9341U) LCD_InitILI9341();
  else if (lcddev.id == 0x7789U) LCD_InitST7789();
  else { LCD_Backlight(1U); return 0; }
  LCD_SetDirection(LCD_DIR_LANDSCAPE);
  LCD_Clear(LCD_BLACK);
  LCD_Backlight(1U);
  return 1;
}

void LCD_DisplayOn(void)
{
  LCD_WriteCommand(0x29U);
  LCD_Backlight(1U);
}

void LCD_DisplayOff(void)
{
  LCD_WriteCommand(0x28U);
  LCD_Backlight(0U);
}

void LCD_SetDirection(LCD_Direction direction)
{
  lcddev.direction = direction;

  if (direction == LCD_DIR_LANDSCAPE)
  {
    lcddev.width = 320U;
    lcddev.height = 240U;
    LCD_WriteReg(0x36U, 0xA8U);
  }
  else
  {
    lcddev.width = 240U;
    lcddev.height = 320U;
    LCD_WriteReg(0x36U, 0x08U);
  }

  LCD_SetWindow(0U, 0U, (uint16_t)(lcddev.width - 1U), (uint16_t)(lcddev.height - 1U));
}

void LCD_SetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1)
{
  if (x0 >= lcddev.width)
  {
    x0 = (uint16_t)(lcddev.width - 1U);
  }
  if (x1 >= lcddev.width)
  {
    x1 = (uint16_t)(lcddev.width - 1U);
  }
  if (y0 >= lcddev.height)
  {
    y0 = (uint16_t)(lcddev.height - 1U);
  }
  if (y1 >= lcddev.height)
  {
    y1 = (uint16_t)(lcddev.height - 1U);
  }

  LCD_WriteAddressRange(0x2AU, x0, x1);
  LCD_WriteAddressRange(0x2BU, y0, y1);

  LCD_WriteCommand(0x2CU);
}

void LCD_Clear(uint16_t color)
{
  LCD_SetWindow(0U, 0U, (uint16_t)(lcddev.width - 1U), (uint16_t)(lcddev.height - 1U));
  LCD_WriteDataRepeat(color, (uint32_t)lcddev.width * lcddev.height);
}

void LCD_Fill(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
  uint32_t count;

  if ((x0 >= lcddev.width) || (y0 >= lcddev.height))
  {
    return;
  }
  if (x1 >= lcddev.width)
  {
    x1 = (uint16_t)(lcddev.width - 1U);
  }
  if (y1 >= lcddev.height)
  {
    y1 = (uint16_t)(lcddev.height - 1U);
  }
  if ((x1 < x0) || (y1 < y0))
  {
    return;
  }

  count = (uint32_t)(x1 - x0 + 1U) * (uint32_t)(y1 - y0 + 1U);
  LCD_SetWindow(x0, y0, x1, y1);
  LCD_WriteDataRepeat(color, count);
}

void LCD_FillRect(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color)
{
  if ((width == 0U) || (height == 0U))
  {
    return;
  }

  LCD_Fill(x, y, (uint16_t)(x + width - 1U), (uint16_t)(y + height - 1U), color);
}

void LCD_DrawPoint(uint16_t x, uint16_t y, uint16_t color)
{
  if ((x >= lcddev.width) || (y >= lcddev.height))
  {
    return;
  }

  LCD_SetWindow(x, y, x, y);
  LCD_WriteData(color);
}

void LCD_DrawLine(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
  int32_t dx = (x1 > x0) ? (int32_t)(x1 - x0) : (int32_t)(x0 - x1);
  int32_t sx = (x0 < x1) ? 1 : -1;
  int32_t dy = (y1 > y0) ? -(int32_t)(y1 - y0) : -(int32_t)(y0 - y1);
  int32_t sy = (y0 < y1) ? 1 : -1;
  int32_t err = dx + dy;

  while (1)
  {
    LCD_DrawPoint(x0, y0, color);
    if ((x0 == x1) && (y0 == y1))
    {
      break;
    }

    int32_t e2 = err * 2;
    if (e2 >= dy)
    {
      err += dy;
      x0 = (uint16_t)((int32_t)x0 + sx);
    }
    if (e2 <= dx)
    {
      err += dx;
      y0 = (uint16_t)((int32_t)y0 + sy);
    }
  }
}

void LCD_DrawRectangle(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color)
{
  LCD_DrawLine(x0, y0, x1, y0, color);
  LCD_DrawLine(x1, y0, x1, y1, color);
  LCD_DrawLine(x1, y1, x0, y1, color);
  LCD_DrawLine(x0, y1, x0, y0, color);
}

void LCD_ShowChar(uint16_t x,
                  uint16_t y,
                  char ch,
                  uint16_t text_color,
                  uint16_t back_color,
                  uint8_t scale)
{
  const uint8_t *glyph = LCD_GetGlyph(ch);

  if (scale == 0U)
  {
    scale = 1U;
  }

  LCD_FillRect(x, y, (uint16_t)(6U * scale), (uint16_t)(8U * scale), back_color);

  for (uint8_t row = 0U; row < 7U; row++)
  {
    for (uint8_t col = 0U; col < 5U; col++)
    {
      if ((glyph[row] & (uint8_t)(1U << (4U - col))) != 0U)
      {
        LCD_FillRect((uint16_t)(x + (col * scale)),
                     (uint16_t)(y + (row * scale)),
                     scale,
                     scale,
                     text_color);
      }
    }
  }
}

void LCD_ShowString(uint16_t x,
                    uint16_t y,
                    const char *text,
                    uint16_t text_color,
                    uint16_t back_color,
                    uint8_t scale)
{
  uint16_t start_x = x;
  uint16_t char_width;
  uint16_t char_height;

  if (text == NULL)
  {
    return;
  }

  if (scale == 0U)
  {
    scale = 1U;
  }

  char_width = (uint16_t)(6U * scale);
  char_height = (uint16_t)(8U * scale);

  while (*text != '\0')
  {
    if (*text == '\n')
    {
      x = start_x;
      y = (uint16_t)(y + char_height);
      text++;
      continue;
    }

    if ((x + char_width) > lcddev.width)
    {
      x = start_x;
      y = (uint16_t)(y + char_height);
    }

    if ((y + char_height) > lcddev.height)
    {
      break;
    }

    LCD_ShowChar(x, y, *text, text_color, back_color, scale);
    x = (uint16_t)(x + char_width);
    text++;
  }
}

void LCD_ShowUInt(uint16_t x,
                  uint16_t y,
                  uint32_t value,
                  uint16_t text_color,
                  uint16_t back_color,
                  uint8_t scale)
{
  char rev[10];
  char buf[11];
  uint8_t pos = 0U;
  uint8_t len = 0U;

  do
  {
    rev[len++] = (char)('0' + (value % 10U));
    value /= 10U;
  } while ((value != 0U) && (len < sizeof(rev)));

  while (len > 0U)
  {
    buf[pos++] = rev[--len];
  }
  buf[pos] = '\0';

  LCD_ShowString(x, y, buf, text_color, back_color, scale);
}

void LCD_ShowHex16(uint16_t x,
                   uint16_t y,
                   uint16_t value,
                   uint16_t text_color,
                   uint16_t back_color,
                   uint8_t scale)
{
  char buf[7] = "0X0000";
  static const char hex[] = "0123456789ABCDEF";

  buf[2] = hex[(value >> 12) & 0x0FU];
  buf[3] = hex[(value >> 8) & 0x0FU];
  buf[4] = hex[(value >> 4) & 0x0FU];
  buf[5] = hex[value & 0x0FU];

  LCD_ShowString(x, y, buf, text_color, back_color, scale);
}

void LCD_DemoScreen(void)
{
  const uint16_t colors[] = {
      LCD_RED,
      LCD_GREEN,
      LCD_BLUE,
      LCD_YELLOW,
      LCD_CYAN,
      LCD_MAGENTA,
      LCD_ORANGE,
      LCD_GRAY,
  };
  uint16_t bar_width = (uint16_t)(lcddev.width / (sizeof(colors) / sizeof(colors[0])));

  LCD_Clear(LCD_BLACK);

  for (uint32_t i = 0U; i < (sizeof(colors) / sizeof(colors[0])); i++)
  {
    LCD_FillRect((uint16_t)(i * bar_width), 0U, bar_width, 36U, colors[i]);
  }

  LCD_ShowString(16U, 54U, "HELLO LCD!", LCD_YELLOW, LCD_BLACK, 3U);
  LCD_ShowString(16U, 88U, "ABCDEF 123456", LCD_CYAN, LCD_BLACK, 2U);
  LCD_ShowString(16U, 114U, "STM32F407ZGT6", LCD_GREEN, LCD_BLACK, 2U);
  LCD_ShowString(16U, 140U, "LCD ID:", LCD_WHITE, LCD_BLACK, 2U);
  LCD_ShowHex16(94U, 140U, lcddev.id, LCD_GREEN, LCD_BLACK, 2U);

  LCD_DrawRectangle(8U, 44U, (uint16_t)(lcddev.width - 9U), (uint16_t)(lcddev.height - 9U), LCD_WHITE);

}

/* ST7789 sequence follows the board vendor's 240 x 320 MCU-panel example. */
static void LCD_InitST7789(void)
{
  static const uint8_t gamma_positive[14] = {0xd0, 0x00, 0x02, 0x07, 0x0a, 0x28, 0x32,
                                             0x44, 0x42, 0x06, 0x0e, 0x12, 0x14, 0x17};
  static const uint8_t gamma_negative[14] = {0xd0, 0x00, 0x02, 0x07, 0x0a, 0x28, 0x31,
                                             0x54, 0x47, 0x0e, 0x1c, 0x17, 0x1b, 0x1e};
  LCD_WriteCommand(0x11U); HAL_Delay(120);
  LCD_WriteReg(0x36U, 0x00U); LCD_WriteReg(0x3aU, 0x05U);
  LCD_WriteCommand(0xb2U);
  LCD_WriteData(0x0cU); LCD_WriteData(0x0cU); LCD_WriteData(0x00U);
  LCD_WriteData(0x33U); LCD_WriteData(0x33U);
  LCD_WriteReg(0xb7U, 0x35U); LCD_WriteReg(0xbbU, 0x32U);
  LCD_WriteReg(0xc0U, 0x0cU); LCD_WriteReg(0xc2U, 0x01U);
  LCD_WriteReg(0xc3U, 0x10U); LCD_WriteReg(0xc4U, 0x20U); LCD_WriteReg(0xc6U, 0x0fU);
  LCD_WriteCommand(0xd0U); LCD_WriteData(0xa4U); LCD_WriteData(0xa1U);
  LCD_WriteCommand(0xe0U);
  for (unsigned i = 0; i < sizeof gamma_positive; ++i) LCD_WriteData(gamma_positive[i]);
  LCD_WriteCommand(0xe1U);
  for (unsigned i = 0; i < sizeof gamma_negative; ++i) LCD_WriteData(gamma_negative[i]);
  LCD_WriteCommand(0x29U); HAL_Delay(20);
}

static void LCD_InitILI9341(void)
{
  LCD_WriteCommand(0x01U);
  HAL_Delay(50);

  LCD_WriteCommand(0xCFU);
  LCD_WriteData(0x00U);
  LCD_WriteData(0xC1U);
  LCD_WriteData(0x30U);

  LCD_WriteCommand(0xEDU);
  LCD_WriteData(0x64U);
  LCD_WriteData(0x03U);
  LCD_WriteData(0x12U);
  LCD_WriteData(0x81U);

  LCD_WriteCommand(0xE8U);
  LCD_WriteData(0x85U);
  LCD_WriteData(0x00U);
  LCD_WriteData(0x78U);

  LCD_WriteCommand(0xCBU);
  LCD_WriteData(0x39U);
  LCD_WriteData(0x2CU);
  LCD_WriteData(0x00U);
  LCD_WriteData(0x34U);
  LCD_WriteData(0x02U);

  LCD_WriteCommand(0xF7U);
  LCD_WriteData(0x20U);

  LCD_WriteCommand(0xEAU);
  LCD_WriteData(0x00U);
  LCD_WriteData(0x00U);

  LCD_WriteReg(0xC0U, 0x23U);
  LCD_WriteReg(0xC1U, 0x10U);

  LCD_WriteCommand(0xC5U);
  LCD_WriteData(0x3EU);
  LCD_WriteData(0x28U);

  LCD_WriteReg(0xC7U, 0x86U);
  LCD_WriteReg(0x36U, 0x48U);
  LCD_WriteReg(0x3AU, 0x55U);

  LCD_WriteCommand(0xB1U);
  LCD_WriteData(0x00U);
  LCD_WriteData(0x18U);

  LCD_WriteCommand(0xB6U);
  LCD_WriteData(0x08U);
  LCD_WriteData(0x82U);
  LCD_WriteData(0x27U);

  LCD_WriteReg(0xF2U, 0x00U);
  LCD_WriteReg(0x26U, 0x01U);

  LCD_WriteCommand(0xE0U);
  LCD_WriteData(0x0FU);
  LCD_WriteData(0x31U);
  LCD_WriteData(0x2BU);
  LCD_WriteData(0x0CU);
  LCD_WriteData(0x0EU);
  LCD_WriteData(0x08U);
  LCD_WriteData(0x4EU);
  LCD_WriteData(0xF1U);
  LCD_WriteData(0x37U);
  LCD_WriteData(0x07U);
  LCD_WriteData(0x10U);
  LCD_WriteData(0x03U);
  LCD_WriteData(0x0EU);
  LCD_WriteData(0x09U);
  LCD_WriteData(0x00U);

  LCD_WriteCommand(0xE1U);
  LCD_WriteData(0x00U);
  LCD_WriteData(0x0EU);
  LCD_WriteData(0x14U);
  LCD_WriteData(0x03U);
  LCD_WriteData(0x11U);
  LCD_WriteData(0x07U);
  LCD_WriteData(0x31U);
  LCD_WriteData(0xC1U);
  LCD_WriteData(0x48U);
  LCD_WriteData(0x08U);
  LCD_WriteData(0x0FU);
  LCD_WriteData(0x0CU);
  LCD_WriteData(0x31U);
  LCD_WriteData(0x36U);
  LCD_WriteData(0x0FU);

  LCD_WriteCommand(0x11U);
  HAL_Delay(120);
  LCD_WriteCommand(0x29U);
  HAL_Delay(20);
}
