/*
 * Copyright (c) 2023 Beijing HuaQing YuanJian Education Technology Co., Ltd
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *    http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "oled_show_task.h"

#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>
#include <stdbool.h>

#include "hi_uart.h"
#include "hi_io.h"
#include "hi_gpio.h"

#include "ohos_init.h"
#include "cmsis_os2.h"

#include "hal_bsp_wifi.h"
#include "hal_bsp_ssd1306.h"
#include "oled_show_log.h"
#include "sys_config.h"
#include "udp_recv_task.h"

#define COEFFICIENT_1000 1000.0
#define COEFFICIENT_4 4
#define COEFFICIENT_5 5
#define COEFFICIENT_10000 10000
/* 低电量阈值: 小车启动电压5V, 阈值设在4.5V(4500mV), 低于此电压才报警/关机 */
#define MIN_BATTERY_VOL 4500 // mV
#define MIN_DISTANCE_VOL 100 // mm
// OLED显示屏显示任务
uint8_t oledShowBuff[20] = {0};
#define OLED_SHOW_TASK_TIME (50 * 1000) // us
uint8_t led_status = 0;
uint8_t buzzer_status = 0;

// 切换小车的工作状态
char *get_CurrentCarStatus(system_value_t sys)
{
    char *data = NULL;
    switch (sys.car_status) {
        case CAR_STATUS_ON:
            data = "on";
            break;
        case CAR_STATUS_OFF:
            data = "off";
            break;
        case CAR_STATUS_RUN:
            data = "run";
            break;
        case CAR_STATUS_BACK:
            data = "back";
            break;
        case CAR_STATUS_LEFT:
            data = "left";
            break;
        case CAR_STATUS_RIGHT:
            data = "right";
            break;
        case CAR_STATUS_STOP:
            data = "stop";
            break;
        case CAR_STATUS_L_SPEED:
            data = "low";
            break;
        case CAR_STATUS_M_SPEED:
            data = "middle";
            break;
        case CAR_STATUS_H_SPEED:
            data = "high";
            break;
        default:
            data = "    ";
            break;
    }
    
    return data;
}

void oled_show_task(void)
{
    // 在界面第一行显示 IP地址(未连路由器时显示AP热点地址, 手机连热点控车)
    const char *wifi_ip = WiFi_GetLocalIP();
    if (wifi_ip[0] == '\0') {
        wifi_ip = "192.168.5.1";
    }
    SSD1306_ShowStr(OLED_TEXT16_COLUMN_0, OLED_TEXT16_LINE_0, (uint8_t *)wifi_ip, TEXT_SIZE_16);
    te_car_status_t last_car_status = (te_car_status_t)0xFF; // 初始化成非法值, 保证第一帧状态一定上屏
    uint8_t t_times = 0;
    uint8_t t_flag = 0;
    while (1) {
        /* 显示小车底盘的电量 */
        memset_s((char *)oledShowBuff, sizeof(oledShowBuff), 0, sizeof(oledShowBuff));
        if (sprintf_s((char *)oledShowBuff, sizeof(oledShowBuff), "power: %02.01fV",
                      (float)(systemValue.battery_voltage) / COEFFICIENT_1000) > 0) {
            SSD1306_ShowStr(OLED_TEXT16_COLUMN_0, OLED_TEXT16_LINE_1, oledShowBuff, TEXT_SIZE_16);
        }

        /* 显示小车当前的状态 */
        if (systemValue.car_status != last_car_status) {
            SSD1306_ShowStr(OLED_TEXT16_COLUMN_0, OLED_TEXT16_LINE_2, "                ", TEXT_SIZE_16);
            memset_s((char *)oledShowBuff, sizeof(oledShowBuff), 0, sizeof(oledShowBuff));
            if (sprintf_s((char *)oledShowBuff, sizeof(oledShowBuff), "car: %s",
                          get_CurrentCarStatus(systemValue)) > 0) {
                SSD1306_ShowStr(OLED_TEXT16_COLUMN_0, OLED_TEXT16_LINE_2, oledShowBuff, TEXT_SIZE_16);
            }
            last_car_status = systemValue.car_status;
        }

        /* 显示小车当前的速度 */
        memset_s((char *)oledShowBuff, sizeof(oledShowBuff), 0, sizeof(oledShowBuff));
        if (sprintf_s((char *)oledShowBuff, sizeof(oledShowBuff), "L: %04d R: %04d", systemValue.left_motor_speed,
                      systemValue.right_motor_speed) > 0) {
            SSD1306_ShowStr(OLED_TEXT16_COLUMN_0, OLED_TEXT16_LINE_3, oledShowBuff, TEXT_SIZE_16);
        }
        
        /* 车的状态检测 电池电量小于10V时
         * (battery_voltage==0表示还没收到STM32上报的真实电压, 不能当低电量处理,
         *  否则上电初期会不停发送power off, 干扰右轮自转排查和手机控制) */
        if (systemValue.battery_voltage > 0 &&
            systemValue.battery_voltage <= MIN_BATTERY_VOL) {
        // 10V
            if (!(t_times % COEFFICIENT_4)) {
            // 200ms    蜂鸣器报警
                /* 关闭电机指令 */
                systemValue.car_status = CAR_STATUS_OFF;
                uart_send_buff("{\"control\":{\"power\":\"off\"}}", strlen("{\"control\":{\"power\":\"off\"}}"));
                /* PCF8574(蜂鸣器)在GPIO9/10, I2C0已给OLED用, 不再访问 */
                // buzzer_status ^= 0x01;
                // buzzer_status ? set_buzzer(true) : set_buzzer(false);
            }
        }

        if ((systemValue.auto_abstacle_flag) && (systemValue.distance <= MIN_DISTANCE_VOL)) {
            /* 停车指令 */
            systemValue.car_status = CAR_STATUS_OFF;
            uart_send_buff("{\"control\":{\"turn\":\"stop\"}}", strlen("{\"control\":{\"turn\":\"stop\"}}"));
            /* PCF8574(蜂鸣器)已不可用 */
            // buzzer_status ^= 0x01;
            // buzzer_status ? set_buzzer(true) : set_buzzer(false);
        } else {
            // set_buzzer(false); // PCF8574已不可用, 不访问
        }

        if (!(t_times % COEFFICIENT_5)) {
            // 500ms    系统状态指示灯 (PCF8574已不可用, 停用)
            // led_status ^= 0x01;
            // led_status ? set_led(true) : set_led(false);
        }
        t_times++;
        usleep(OLED_SHOW_TASK_TIME);
    }
}
