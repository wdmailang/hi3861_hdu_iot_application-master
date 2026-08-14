#include "ssd1306.h"

#include "hi_i2c.h"
#include "hi_gpio.h"
#include "hi_io.h"


#define OLED_ADDR 0x78


static void OLED_WriteCmd(unsigned char cmd)
{

    unsigned char buffer[2];

    buffer[0]=0x00;
    buffer[1]=cmd;


    hi_i2c_write(
        HI_I2C_IDX_0,
        OLED_ADDR,
        buffer,
        2
    );

}



void SSD1306_Init(void)
{


    /*
     I2C初始化
    */

    hi_io_set_func(
        HI_IO_NAME_GPIO_0,
        HI_IO_FUNC_GPIO_0_I2C0_SDA
    );


    hi_io_set_func(
        HI_IO_NAME_GPIO_1,
        HI_IO_FUNC_GPIO_1_I2C0_SCL
    );


    hi_i2c_init(
        HI_I2C_IDX_0,
        400000
    );



    OLED_WriteCmd(0xAE);

    OLED_WriteCmd(0x20);
    OLED_WriteCmd(0x00);

    OLED_WriteCmd(0xA8);
    OLED_WriteCmd(0x3F);


    OLED_WriteCmd(0xD3);
    OLED_WriteCmd(0x00);


    OLED_WriteCmd(0x40);


    OLED_WriteCmd(0x8D);
    OLED_WriteCmd(0x14);


    OLED_WriteCmd(0xAF);

}



void SSD1306_Clear(void)
{

    //这里先留空

}



void SSD1306_ShowString(
unsigned char x,
unsigned char y,
const char *str)
{


    //这里后面添加字体库


}