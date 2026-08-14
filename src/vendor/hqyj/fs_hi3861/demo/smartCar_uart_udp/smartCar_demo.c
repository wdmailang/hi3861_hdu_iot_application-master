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

#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include <stdlib.h>

#include "ohos_init.h"
#include "cmsis_os2.h"

#include "hi_io.h"
#include "hi_gpio.h"
#include "hi_uart.h"
#include "iot_pwm.h"
#include "iot_watchdog.h"

#include "hal_bsp_ssd1306.h"
#include "hal_bsp_nfc.h"
#include "hal_bsp_nfc_to_wifi.h"
#include "hal_bsp_wifi.h"
#include "hal_bsp_pcf8574.h"
#include "hal_bsp_aw2013.h"

#include "sys_config.h"
#include "oled_show_log.h"
#include "oled_show_task.h"
#include "udp_send_task.h"
#include "udp_recv_task.h"
#include "motor_control.h"

#include "lwip/netifapi.h"
#include "lwip/sockets.h"
#include "lwip/api_shell.h"

osThreadId_t oled_show_task_id;
osThreadId_t udp_send_task_id;
osThreadId_t udp_recv_task_id;
tn_pcf8574_io_t pcf8574_io;

system_value_t systemValue = {0}; // 系统全局变量

#define TASK_STACK_SIZE (1024 * 5)

/**
 * @brief  串口初始化
 * @note   与STM32单片机之间的串口通信
 * @retval None
 */
void uart_init(void)
{
    uint32_t ret = 0;

    /* 直接把GPIO11/12复用为UART2引脚.
     * 注意: 不要再先拉低电平再切换——那会在STM32的RX线上产生一个约10ms的
     * break电平(持续低电平), 部分STM32固件会把break误判成控制指令, 触发右轮自转. */
    hi_io_set_func(HI_IO_NAME_GPIO_11, HI_IO_FUNC_GPIO_11_UART2_TXD);
    hi_io_set_func(HI_IO_NAME_GPIO_12, HI_IO_FUNC_GPIO_12_UART2_RXD);

    hi_uart_attribute uart_param = {
        .baud_rate = 115200,
        .data_bits = 8,
        .stop_bits = 1,
        .parity = 0,
    };
    ret = hi_uart_init(HI_UART_IDX_2, &uart_param, NULL);
    if (ret != HI_ERR_SUCCESS) {
        printf("hi uart init is faild.\r\n");
    }

    /* 等待UART硬件稳定.
     * STM32上电默认电机处于停止状态, 所以启动时不需要主动发停机指令,
     * 只在手机发UDP指令时才动. */
    usleep(100 * 1000); // 100ms
}

int nfc_connect_wifi_init(void)
{
    /********************************* NFC碰一碰联网 *********************************/
    uint8_t ndefLen = 0;      // ndef包的长度
    uint8_t ndef_Header = 0;  // ndef消息开始标志位-用不到
    uint32_t result_code = 0; // 函数的返回值
    // 读整个数据的包头部分，读出整个数据的长度
    if ((result_code = NT3HReadHeaderNfc(&ndefLen, &ndef_Header)) != true) {
        printf("NT3HReadHeaderNfc is failed. result_code = %d\r\n", result_code);
        return -1;
    }
    ndefLen += NDEF_HEADER_SIZE; // 加上头部字节
    if (ndefLen <= NDEF_HEADER_SIZE) {
        printf("ndefLen <= 2\r\n");
        return -1;
    }
    
    uint8_t *ndefBuff = (uint8_t *)malloc(ndefLen + 1);
    if (ndefBuff == NULL) {
        printf("ndefBuff malloc is Falied!\r\n");
        return -1;
    }

    if ((result_code = get_NDEFDataPackage(ndefBuff, ndefLen)) != HI_ERR_SUCCESS) {
        printf("get_NDEFDataPackage is failed. result_code = %d\r\n", result_code);
        return -1;
    }

    printf("start print ndefBuff.\r\n");
    for (size_t i = 0; i < ndefLen; i++) {
        printf("0x%x ", ndefBuff[i]);
    }
    printf("\n");

    while (NFC_configuresWiFiNetwork(ndefBuff) != WIFI_SUCCESS) {
        printf("nfc connect wifi is failed!\r\n");
        oled_consle_log("wifi no.");
        sleep(1);
        SSD1306_CLS(); // 清屏
    }
    oled_consle_log("wifi yes.");
    return 0;
}

int udp_server_init(void)
{
    int result_code = 0; // 函数的返回值
    /********************************** 创建UDP服务端 **********************************/
    printf("udp server listening on 0.0.0.0:%d\r\n", UDP_PORT);
    // 创建socket
    if ((systemValue.udp_socket_fd = socket(AF_INET, SOCK_DGRAM, 0)) == -1) {
        printf("create socket failed!\r\n");
        return -1;
    }

    // 命名套接字
    struct sockaddr_in local;
    local.sin_family = AF_INET;                           // IPV4
    local.sin_port = htons(UDP_PORT);                     // 端口号
    // 绑定0.0.0.0: 监听所有网口(wlan0 + ap0), 手机连开发板AP热点(192.168.5.1)
    // 也能直接控制, 不再依赖是否连接路由器
    local.sin_addr.s_addr = htonl(INADDR_ANY);

    // 绑定端口号
    result_code = bind(systemValue.udp_socket_fd, (const struct sockaddr *)&local, sizeof(local));
    if (result_code < 0) {
        printf("udp server bind IP is failed.\r\n");
        return -1;
    } else {
        printf("udp server bind IP is success.");
    }

    SSD1306_CLS(); // 清屏
    return 0;
}
void smartCar_peripheral_init(void)
{
    /********************************** 外设初始化 **********************************/
    /* 本硬件为Hi3861直驱电机, 电机接GPIO5/6/9/10(PWM), 不需要STM32.
     * 所以不初始化UART2, 直接初始化电机PWM. */
    IoTWatchDogDisable();   // 防止开机自检期间看门狗复位
    GA12N20Init();   // 电机PWM初始化
    car_stop();      // 默认停止, 防止上电乱动

    /* 【临时调试·排查左轮】开机自检(无需WiFi/App), 全程约20秒.
     * 每段串口打印 [LFTEST xxx], 观察左轮每段是否转动:
     *   A段(GPIO电平)不动         -> 左电机/接线/L9110S(U8)硬件问题, 软件无解, 只能修硬件
     *   A段动、B/C段(PWM)不动     -> 硬件PWM2/PWM3通道异常, 把 motor_control.c 里
     *                                LEFT_GPIO_FALLBACK 改为 1 重烧, 左轮即可 GPIO 直驱转动
     *   A/B/C段都动                -> 之前多半是旧固件没重烧/观察漏了
     * 排查完左轮后删除本段. */
    hi_gpio_init();
    hi_io_set_func(HI_IO_NAME_GPIO_5, HI_IO_FUNC_GPIO_5_GPIO);
    hi_io_set_func(HI_IO_NAME_GPIO_6, HI_IO_FUNC_GPIO_6_GPIO);
    hi_gpio_set_dir(HI_IO_NAME_GPIO_5, HI_GPIO_DIR_OUT);
    hi_gpio_set_dir(HI_IO_NAME_GPIO_6, HI_GPIO_DIR_OUT);

    printf("[LFTEST A1] GPIO5=1 GPIO6=0 (左轮应正转) 2s\r\n");
    hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_5, HI_GPIO_VALUE1);
    hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_6, HI_GPIO_VALUE0);
    usleep(2 * 1000 * 1000);

    printf("[LFTEST A2] GPIO5=0 GPIO6=1 (左轮应反转) 2s\r\n");
    hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_5, HI_GPIO_VALUE0);
    hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_6, HI_GPIO_VALUE1);
    usleep(2 * 1000 * 1000);

    printf("[LFTEST A3] GPIO5=1 GPIO6=1 (双高) 1.5s\r\n");
    hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_5, HI_GPIO_VALUE1);
    hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_6, HI_GPIO_VALUE1);
    usleep(1500 * 1000);

    printf("[LFTEST A4] GPIO5=0 GPIO6=0 (停止) 0.5s\r\n");
    hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_5, HI_GPIO_VALUE0);
    hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_6, HI_GPIO_VALUE0);
    usleep(500 * 1000);

    /* 恢复电机PWM引脚复用 */
    GA12N20Init();
    car_stop();

    /* B) 硬件PWM驱动 (官方频率 65535, 与出厂直驱固件一致)
     * 注意: 不能用 2kHz —— IoTPwmStart 内部要求 160000000/freq <= 65535,
     * 即 freq 必须 >= 2442, 传 2000 会被驱动直接拒绝(返回 IOT_FAILURE), 等于空跑 */
    printf("[LFTEST B1] 硬件PWM PWM2@65535 (左轮应正转) 2s\r\n");
    car_left_wheel_forward();   /* PWM2 = GPIO5 = 左轮IB */
    usleep(2 * 1000 * 1000);
    car_stop();
    usleep(200 * 1000);

    printf("[LFTEST B2] 硬件PWM PWM3@65535 (左轮应反转) 2s\r\n");
    car_left_wheel_backward();  /* PWM3 = GPIO6 = 左轮IA */
    usleep(2 * 1000 * 1000);
    car_stop();
    usleep(200 * 1000);

    /* C) GPIO软件PWM (~1kHz 50%) */
    printf("[LFTEST C1] GPIO软件PWM 50%% (左轮应正转) 2s\r\n");
    car_left_wheel_gpio_pwm(50, 2000);
    car_stop();
    usleep(200 * 1000);

    /* R) 右轮对照: 验证右轮在本次烧录下正常 */
    printf("[LFTEST R1] 右轮 PWM1@65535 (右轮应正转) 2s\r\n");
    car_right_wheel_forward();
    usleep(2 * 1000 * 1000);
    car_stop();
    usleep(200 * 1000);

    printf("[LFTEST R2] 右轮 PWM0@65535 (右轮应反转) 2s\r\n");
    car_right_wheel_backward();
    usleep(2 * 1000 * 1000);
    car_stop();

    /* 自检结束: 恢复到 PWM 直驱默认状态 */
    GA12N20Init();
    car_stop();
    printf("[LFTEST] DONE\r\n");

    SSD1306_Init(); // OLED 显示屏初始化
    SSD1306_CLS();  // 清屏
}
/**
 * @brief  智能小车的入口函数
 * @note
 * @retval None
 */
/* 智能小车的初始化过程(外设+UDP服务端)放到独立任务里执行.
 * 避免阻塞 SYS_RUN 的 run 阶段, 否则会导致 test_board / network_01 无法启动 */
static void smartCar_init_task(void)
{
    smartCar_peripheral_init();
    /* 不走NFC配网: 手机直接连开发板AP热点(FS_Hi3861_AP),
     * 向 192.168.5.1:7788 发UDP指令即可控制小车.
     * 若想恢复NFC碰一碰配网, 取消下面三行注释 */
    // if (nfc_connect_wifi_init() == -1) {
    //     return ;
    // }
    if (udp_server_init() == -1) {
        return ;
    }
    /********************************** 创建线程 **********************************/
    osThreadAttr_t options;
    options.attr_bits = 0;
    options.cb_mem = NULL;
    options.cb_size = 0;
    options.stack_mem = NULL;
    options.stack_size = TASK_STACK_SIZE;

    /********************************** OLED显示任务 **********************************/
    options.name = "oled_show_task";
    options.priority = osPriorityNormal;
    oled_show_task_id = osThreadNew((osThreadFunc_t)oled_show_task, NULL, &options);
    if (oled_show_task_id != NULL) {
        printf("ID = %d, Create oled_show_task_id is OK!\r\n", oled_show_task_id);
    }

    /********************************** UDP发送任务 **********************************/
    options.name = "udp_send_task";
    options.priority = osPriorityNormal;
    udp_send_task_id = osThreadNew((osThreadFunc_t)udp_send_task, NULL, &options);
    if (udp_send_task_id != NULL) {
        printf("ID = %d, Create udp_send_task_id is OK!\r\n", udp_send_task_id);
    }

    /********************************** UDP接收任务 **********************************/
    options.name = "udp_recv_task";
    options.priority = osPriorityNormal1;
    udp_recv_task_id = osThreadNew((osThreadFunc_t)udp_recv_task, NULL, &options);
    if (udp_recv_task_id != NULL) {
        printf("ID = %d, Create udp_recv_task_id is OK!\r\n", udp_recv_task_id);
    }
}

/* 智能小车的入口函数: 只创建初始化任务后立即返回, 不阻塞系统启动 */
static void smartCar_example(void)
{
    osThreadAttr_t options;
    options.name = "smartCar_init";
    options.attr_bits = 0;
    options.cb_mem = NULL;
    options.cb_size = 0;
    options.stack_mem = NULL;
    options.stack_size = TASK_STACK_SIZE;
    options.priority = osPriorityNormal1;
    osThreadNew((osThreadFunc_t)smartCar_init_task, NULL, &options);
}
SYS_RUN(smartCar_example);
