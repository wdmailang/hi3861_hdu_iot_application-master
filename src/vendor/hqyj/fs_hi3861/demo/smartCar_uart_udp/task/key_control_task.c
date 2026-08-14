/*
 * 按键控制任务 (不依赖WiFi/UDP)
 *
 * 板载两个按键:
 *   S1 (GPIO5) = 前进/停止: 按下run, 松开stop
 *   S2 (GPIO6) = 电机使能: 按一下on, 再按一下off
 *
 * 用途: 不连WiFi时直接用物理按键测试Hi3861->STM32的UART通信
 */

#include <stdio.h>
#include <unistd.h>
#include <string.h>

#include "ohos_init.h"
#include "cmsis_os2.h"

#include "hi_io.h"
#include "hi_gpio.h"

#include "sys_config.h"
#include "uart_recv_task.h"
#include "udp_recv_task.h"
#include "oled_show_task.h"
#include "motor_control.h"

#define KEY1_PIN   HI_IO_NAME_GPIO_5   // S1
#define KEY2_PIN   HI_IO_NAME_GPIO_6   // S2

#define KEY_DEBOUNCE_MS 50   // 消抖延时

/* 读取按键: 返回1=按下(低电平), 0=松开(高电平, 上拉) */
static int key_pressed(hi_io_name pin)
{
    hi_gpio_value val;
    hi_gpio_get_input_val(pin, &val);
    return (val == HI_GPIO_VALUE0) ? 1 : 0;
}

/* GPIO初始化: 上拉输入 */
static void key_gpio_init(void)
{
    hi_gpio_init();

    hi_io_set_pull(KEY1_PIN, HI_IO_PULL_UP);
    hi_io_set_func(KEY1_PIN, HI_IO_FUNC_GPIO_5_GPIO);
    hi_gpio_set_dir(KEY1_PIN, HI_GPIO_DIR_IN);

    hi_io_set_pull(KEY2_PIN, HI_IO_PULL_UP);
    hi_io_set_func(KEY2_PIN, HI_IO_FUNC_GPIO_6_GPIO);
    hi_gpio_set_dir(KEY2_PIN, HI_GPIO_DIR_IN);
}

void key_control_task(void)
{
    int s1_last = 0;     // S1上一次状态
    int s2_last = 0;     // S2上一次状态
    int motor_on = 0;    // 电机使能标志

    key_gpio_init();
    printf("Key control task started. S1=run/stop, S2=on/off\r\n");

    while (1) {
        int s1 = key_pressed(KEY1_PIN);
        int s2 = key_pressed(KEY2_PIN);

        /* S1: 下降沿触发前进, 上升沿触发停止 */
        if (s1 && !s1_last) {
            printf("[KEY] S1 pressed -> run\r\n");
            systemValue.car_status = CAR_STATUS_RUN;
            car_forward();
        } else if (!s1 && s1_last) {
            printf("[KEY] S1 released -> stop\r\n");
            systemValue.car_status = CAR_STATUS_STOP;
            car_stop();
        }
        s1_last = s1;

        /* S2: 下降沿翻转电机使能 */
        if (s2 && !s2_last) {
            motor_on = !motor_on;
            if (motor_on) {
                printf("[KEY] S2 pressed -> power on\r\n");
                systemValue.car_status = CAR_STATUS_ON;
            } else {
                printf("[KEY] S2 pressed -> power off\r\n");
                systemValue.car_status = CAR_STATUS_OFF;
                car_stop();
            }
            usleep(300 * 1000); // 防止双击
        }
        s2_last = s2;

        usleep(KEY_DEBOUNCE_MS * 1000); // 50ms轮询
    }
}
