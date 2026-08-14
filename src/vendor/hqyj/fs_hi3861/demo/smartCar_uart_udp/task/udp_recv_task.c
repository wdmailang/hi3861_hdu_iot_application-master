/*
 * Copyright (c) 2023 Beijing HuaQing YuanJian Education Technology Co., Ltd
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 */

#include "udp_recv_task.h"
#include "udp_send_task.h"
#include "uart_recv_task.h"
#include "motor_control.h"

#include <stdio.h>
#include <string.h>

#include "ohos_init.h"
#include "cmsis_os2.h"
#include "hi_uart.h"

#include "sys_config.h"

#include "lwip/sockets.h"


/* UDP接收缓冲区 */
char udp_recvBuff[128] = {0};

/* UART发送缓冲区 */
char uart_sendBuff[128] = {0};


/*
 * 发送运动控制命令 (前进/后退/左转/右转/停止)
 * turn_cmd: 方向指令 ("run" / "back" / "left" / "right" / "stop")
 * left_pwm / right_pwm: 左右电机的PWM值
 */
void uart_send_control(const char *turn_cmd, uint16_t left_pwm, uint16_t right_pwm)
{
    memset_s(uart_sendBuff, sizeof(uart_sendBuff), 0, sizeof(uart_sendBuff));

    sprintf_s(uart_sendBuff, sizeof(uart_sendBuff),
              "{\"control\":{\"turn\":\"%s\",\"pwm\":{\"L_Motor\":%d,\"R_Motor\":%d}}}",
              turn_cmd, left_pwm, right_pwm);

    printf("UART send: %s\r\n", uart_sendBuff);

    uart_send_buff((unsigned char *)uart_sendBuff, strlen(uart_sendBuff));
}


/*
 * 发送电机 开启/关闭 命令
 * power_cmd: "on" 或 "off"
 */
void uart_send_power(const char *power_cmd)
{
    memset_s(uart_sendBuff, sizeof(uart_sendBuff), 0, sizeof(uart_sendBuff));

    sprintf_s(uart_sendBuff, sizeof(uart_sendBuff),
              "{\"control\":{\"power\":\"%s\"}}", power_cmd);

    printf("UART send: %s\r\n", uart_sendBuff);

    uart_send_buff((unsigned char *)uart_sendBuff, strlen(uart_sendBuff));
}


/*
 * UDP接收任务
 *
 * 手机通过UDP(端口7788)发送指令,支持以下内容:
 *
 *  方向:  run / back / left / right / stop
 *  单轮:  leftf (左轮向前) / leftb (左轮向后) / rightf (右轮向前) / night (右轮向后)
 *  电源:  on / off
 *  速度:  low / middle / high
 */
void udp_recv_task(void)
{
    socklen_t len;

    while (1) {

        memset_s(udp_recvBuff, sizeof(udp_recvBuff), 0, sizeof(udp_recvBuff));

        len = sizeof(client);

        int recv_len = recvfrom(
            systemValue.udp_socket_fd,
            udp_recvBuff,
            sizeof(udp_recvBuff) - 1,
            0,
            (struct sockaddr *)&client,
            &len
        );

        if (recv_len > 0) {

            /* 添加字符串结束符 */
            udp_recvBuff[recv_len] = '\0';

            /* 去掉网络调试工具可能附加的尾随 \r\n */
            while (recv_len > 0 &&
                   (udp_recvBuff[recv_len - 1] == '\r' ||
                    udp_recvBuff[recv_len - 1] == '\n')) {
                udp_recvBuff[--recv_len] = '\0';
            }

            printf("UDP recv: %s\r\n", udp_recvBuff);

            /* ---- 运动方向控制 ---- */
            if (strcmp(udp_recvBuff, "run") == 0) {
                printf("Car forward!\r\n");
                systemValue.car_status = CAR_STATUS_RUN;
                car_forward();
            } else if (strcmp(udp_recvBuff, "back") == 0) {
                printf("Car backward!\r\n");
                systemValue.car_status = CAR_STATUS_BACK;
                car_backward();
            } else if (strcmp(udp_recvBuff, "left") == 0) {
                printf("Car left!\r\n");
                systemValue.car_status = CAR_STATUS_LEFT;
                car_left();
            } else if (strcmp(udp_recvBuff, "right") == 0) {
                printf("Car right!\r\n");
                systemValue.car_status = CAR_STATUS_RIGHT;
                car_right();
            } else if (strcmp(udp_recvBuff, "night") == 0) {
                printf("Right wheel backward!\r\n");
                systemValue.car_status = CAR_STATUS_RIGHT_WHEEL_BACKWARD;
                car_right_wheel_backward();
            } else if (strcmp(udp_recvBuff, "leftf") == 0) {
                printf("Left wheel forward!\r\n");
                systemValue.car_status = CAR_STATUS_LEFT_WHEEL_FORWARD;
                car_left_wheel_forward();
            } else if (strcmp(udp_recvBuff, "leftb") == 0) {
                printf("Left wheel backward!\r\n");
                systemValue.car_status = CAR_STATUS_LEFT_WHEEL_BACKWARD;
                car_left_wheel_backward();
            } else if (strcmp(udp_recvBuff, "rightf") == 0) {
                printf("Right wheel forward!\r\n");
                systemValue.car_status = CAR_STATUS_RIGHT_WHEEL_FORWARD;
                car_right_wheel_forward();
            } else if (strcmp(udp_recvBuff, "stop") == 0) {
                printf("Car stop!\r\n");
                systemValue.car_status = CAR_STATUS_STOP;
                car_stop();
            }
            /* ---- 电机开关控制 ---- */
            else if (strcmp(udp_recvBuff, "on") == 0) {
                printf("Motor on!\r\n");
                systemValue.car_status = CAR_STATUS_ON;
                /* 电机已初始化完成, on 仅作为状态标记, 不执行额外动作 */
            } else if (strcmp(udp_recvBuff, "off") == 0) {
                printf("Motor off!\r\n");
                systemValue.car_status = CAR_STATUS_OFF;
                car_stop();
            }
            /* ---- 三档速度控制 ---- */
            else if (strcmp(udp_recvBuff, "low") == 0) {
                printf("Car low speed!\r\n");
                systemValue.car_status = CAR_STATUS_L_SPEED;
                car_forward();
            } else if (strcmp(udp_recvBuff, "middle") == 0) {
                printf("Car middle speed!\r\n");
                systemValue.car_status = CAR_STATUS_M_SPEED;
                car_forward();
            } else if (strcmp(udp_recvBuff, "high") == 0) {
                printf("Car high speed!\r\n");
                systemValue.car_status = CAR_STATUS_H_SPEED;
                car_forward();
            } else {
                printf("Unknown cmd: %s\r\n", udp_recvBuff);
            }
        }
    }
}
