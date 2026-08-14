#ifndef SSD1306_H
#define SSD1306_H


void SSD1306_Init(void);

void SSD1306_Clear(void);

void SSD1306_ShowString(
    unsigned char x,
    unsigned char y,
    const char *str
);


#endif