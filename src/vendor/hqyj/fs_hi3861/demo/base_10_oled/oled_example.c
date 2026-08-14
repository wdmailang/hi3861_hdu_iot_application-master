#include <stdio.h>

#include "ohos_init.h"
#include "cmsis_os2.h"

#include "ssd1306.h"



static void OLED_Task(void)
{


    printf("OLED start\n");


    SSD1306_Init();


    SSD1306_Clear();



    printf("OLED init ok\n");


}



static void OLED_Demo(void)
{

    osThreadAttr_t attr;


    attr.name="OLED_Task";

    attr.stack_size=1024;

    attr.priority=25;



    osThreadNew(
        OLED_Task,
        NULL,
        &attr
    );


}



APP_FEATURE_INIT(OLED_Demo);