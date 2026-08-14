#include <stdio.h>
#include "ohos_init.h"
#include "cmsis_os2.h"

#include "iot_gpio.h"
#include "iot_i2c.h"
#include "hi_io.h"
#include "hi_errno.h"

#include "hal_bsp_ssd1306.h"


#define OLED_I2C_BAUDRATE (400*1000)


void aaa(void)
{

    printf("OLED START\r\n");


    IoTGpioInit(HI_IO_NAME_GPIO_13);
    IoTGpioInit(HI_IO_NAME_GPIO_14);


    hi_io_set_func(
        HI_IO_NAME_GPIO_13,
        HI_IO_FUNC_GPIO_13_I2C0_SDA
    );


    hi_io_set_func(
        HI_IO_NAME_GPIO_14,
        HI_IO_FUNC_GPIO_14_I2C0_SCL
    );


    IoTI2cInit(0, OLED_I2C_BAUDRATE);


    osDelay(200);


    if (SSD1306_Init() != HI_ERR_SUCCESS) {
        printf("SSD1306 init failed\r\n");
        return;
    }


    SSD1306_CLS();
    SSD1306_ShowStr(0, 0, (unsigned char *)"HelloWorld", TEXT_SIZE_8);


    printf("OLED DONE\r\n");

}


SYS_RUN(aaa);