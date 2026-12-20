#ifndef __BSP_LCD_H
#define __BSP_LCD_H

#ifdef __cplusplus
extern "C" {
#endif

#include <stdint.h>

#define LCD_WHITE   0xFFFFU
#define LCD_BLACK   0x0000U
#define LCD_BLUE    0x001FU
#define LCD_RED     0xF800U
#define LCD_GREEN   0x07E0U
#define LCD_CYAN    0x07FFU
#define LCD_MAGENTA 0xF81FU
#define LCD_YELLOW  0xFFE0U
#define LCD_ORANGE  0xFD20U
#define LCD_GRAY    0x8410U
#define LCD_NAVY    0x000FU

typedef enum
{
  LCD_DIR_PORTRAIT = 0,
  LCD_DIR_LANDSCAPE = 1
} LCD_Direction;

typedef struct
{
  uint16_t id;
  uint16_t width;
  uint16_t height;
  LCD_Direction direction;
} LCD_DeviceTypeDef;

extern LCD_DeviceTypeDef lcddev;

/* Returns 1 only when a supported controller ID is detected. */
int LCD_Init(void);
extern volatile uint16_t lcd_id_d3, lcd_id_04;
uint16_t LCD_ReadID(void);
void LCD_Backlight(uint8_t on);
void LCD_DisplayOn(void);
void LCD_DisplayOff(void);
void LCD_SetDirection(LCD_Direction direction);
void LCD_SetWindow(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1);
void LCD_Clear(uint16_t color);
void LCD_Fill(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color);
void LCD_FillRect(uint16_t x, uint16_t y, uint16_t width, uint16_t height, uint16_t color);
void LCD_DrawPoint(uint16_t x, uint16_t y, uint16_t color);
void LCD_DrawLine(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color);
void LCD_DrawRectangle(uint16_t x0, uint16_t y0, uint16_t x1, uint16_t y1, uint16_t color);
void LCD_ShowChar(uint16_t x,
                  uint16_t y,
                  char ch,
                  uint16_t text_color,
                  uint16_t back_color,
                  uint8_t scale);
void LCD_ShowString(uint16_t x,
                    uint16_t y,
                    const char *text,
                    uint16_t text_color,
                    uint16_t back_color,
                    uint8_t scale);
void LCD_ShowUInt(uint16_t x,
                  uint16_t y,
                  uint32_t value,
                  uint16_t text_color,
                  uint16_t back_color,
                  uint8_t scale);
void LCD_ShowHex16(uint16_t x,
                   uint16_t y,
                   uint16_t value,
                   uint16_t text_color,
                   uint16_t back_color,
                   uint8_t scale);
void LCD_DemoScreen(void);

#ifdef __cplusplus
}
#endif

#endif /* __BSP_LCD_H */
