/*
 * motor_control.c — 直接 PWM 驱动电机 (移植自 histreaming_demo)
 *
 * 硬件: Hi3861 直接接电机驱动芯片, 无需 STM32
 *   左电机: GPIO5(PWM2) + GPIO6(PWM3)
 *   右电机: GPIO9(PWM0) + GPIO10(PWM1)
 */

#include <stdio.h>
#include <unistd.h>

#include "ohos_init.h"
#include "cmsis_os2.h"
#include "hi_io.h"
#include "hi_gpio.h"
#include "hi_pwm.h"
#include "hi_time.h"
#include "iot_pwm.h"
#include "motor_control.h"

#define IOT_PWM_PORT_PWM0   0
#define IOT_PWM_PORT_PWM1   1
#define IOT_PWM_PORT_PWM2   2
#define IOT_PWM_PORT_PWM3   3
/* 用官方 IoTPwmStart(port, 占空比%, 频率Hz) 驱动电机。
 * IoTPwmStart 内部会把"频率Hz"和"占空比%"换算成底层 hi_pwm_start 的分频系数/计数值:
 *   hiFreq = 160000000 / freq
 *   hiDuty = duty% * hiFreq / 100
 *
 * 2026-08-13 修正:
 *   出厂/官方直驱固件(IOT_FREQ=65535)在同一套底盘上双轮都能转;
 *   之前改成 4000(4kHz) 后右轮转、左轮不动, 而官方代码用的就是 65535.
 *   所以本板 L9110S 的可靠区间应按出厂固件取 65535, 不再用 4kHz.
 *   (旧的"65535 双轮不转 / 4000 可靠"结论是在"旧固件没重烧"的混乱期测的, 不可靠) */
#define IOT_FREQ            65535   /* 期望频率 Hz, 与出厂/官方直驱固件一致 */
#define IOT_DUTY1           50      /* 前进/后退占空比 % */
#define IOT_DUTY2           50      /* 转向占空比 % */

/* 左轮驱动后备开关:
 *   0 = 硬件PWM2/PWM3 驱动左轮 (与右轮一致, 默认)
 *   1 = GPIO5/6 电平直驱左轮 (绕过硬件PWM通道)
 *
 * 适用: 当硬件PWM2/PWM3 通道输出异常导致左轮不动, 但 GPIO 电平能让
 * 左轮转动时(开机自检 A 段动、B 段不动), 把这个开关改成 1 重烧,
 * 左轮就能用 GPIO 直驱强制转动. 此时左轮为全速/定速, 发 run/back
 * 指令自动恢复 PWM 复用, 左右逻辑不受影响. */
#define LEFT_GPIO_FALLBACK  0

/* 电机引脚定义 */
#define LEFT_MOTOR_A    HI_IO_NAME_GPIO_5   /* 左轮 IB */
#define LEFT_MOTOR_B    HI_IO_NAME_GPIO_6   /* 左轮 IA */
#define RIGHT_MOTOR_A   HI_IO_NAME_GPIO_9
#define RIGHT_MOTOR_B   HI_IO_NAME_GPIO_10

void GA12N20Init(void)
{
    hi_u32 ret;

    /* 左电机 GPIO5, GPIO6; 右电机 GPIO9, GPIO10 */
    hi_gpio_init();

    hi_io_set_func(LEFT_MOTOR_A, HI_IO_FUNC_GPIO_5_PWM2_OUT);
    hi_io_set_func(LEFT_MOTOR_B, HI_IO_FUNC_GPIO_6_PWM3_OUT);
    hi_io_set_func(RIGHT_MOTOR_A, HI_IO_FUNC_GPIO_9_PWM0_OUT);
    hi_io_set_func(RIGHT_MOTOR_B, HI_IO_FUNC_GPIO_10_PWM1_OUT);

    hi_gpio_set_dir(LEFT_MOTOR_A, HI_GPIO_DIR_OUT);
    hi_gpio_set_dir(LEFT_MOTOR_B, HI_GPIO_DIR_OUT);
    hi_gpio_set_dir(RIGHT_MOTOR_A, HI_GPIO_DIR_OUT);
    hi_gpio_set_dir(RIGHT_MOTOR_B, HI_GPIO_DIR_OUT);

    /* IoTPwmInit 内部会调用 hi_pwm_set_clock(PWM_CLK_160M) 把时钟源设成 160MHz */
    ret = IoTPwmInit(IOT_PWM_PORT_PWM0);
    printf("[PWM] PWM0 init: %u\r\n", ret);
    ret = IoTPwmInit(IOT_PWM_PORT_PWM1);
    printf("[PWM] PWM1 init: %u\r\n", ret);
    ret = IoTPwmInit(IOT_PWM_PORT_PWM2);
    printf("[PWM] PWM2 init: %u\r\n", ret);
    ret = IoTPwmInit(IOT_PWM_PORT_PWM3);
    printf("[PWM] PWM3 init: %u\r\n", ret);
}

/* 重新确认4个电机引脚的PWM复用(幂等).
 * 左轮 GPIO 直驱模式会把 GPIO5/6 切成 GPIO 输出, 之后发任何 PWM 指令前,
 * 由 car_stop() 自动调这里恢复 PWM 复用, 保证左右轮 PWM 指令始终可用. */
static void motor_pwm_mux(void)
{
    hi_gpio_init();
    hi_io_set_func(LEFT_MOTOR_A, HI_IO_FUNC_GPIO_5_PWM2_OUT);
    hi_io_set_func(LEFT_MOTOR_B, HI_IO_FUNC_GPIO_6_PWM3_OUT);
    hi_io_set_func(RIGHT_MOTOR_A, HI_IO_FUNC_GPIO_9_PWM0_OUT);
    hi_io_set_func(RIGHT_MOTOR_B, HI_IO_FUNC_GPIO_10_PWM1_OUT);
    hi_gpio_set_dir(LEFT_MOTOR_A, HI_GPIO_DIR_OUT);
    hi_gpio_set_dir(LEFT_MOTOR_B, HI_GPIO_DIR_OUT);
    hi_gpio_set_dir(RIGHT_MOTOR_A, HI_GPIO_DIR_OUT);
    hi_gpio_set_dir(RIGHT_MOTOR_B, HI_GPIO_DIR_OUT);
}

/* ---- 左轮 GPIO 直驱 (绕过硬件PWM2/PWM3) ----
 * 原理图: 左轮 L9110S(U8) IB=GPIO5, IA=GPIO6.
 * 把 GPIO5/6 切回 GPIO 模式, 用静态电平直接驱动:
 *   正转: IB=1, IA=0 ; 反转: IB=0, IA=1.
 * 注意 GPIO5 同连黄色交通灯(GPIO5=PWM2 复用脚), 直驱时黄灯会亮, 属正常. */
static void left_gpio_io(void)
{
    hi_gpio_init();
    hi_io_set_func(HI_IO_NAME_GPIO_5, HI_IO_FUNC_GPIO_5_GPIO);
    hi_io_set_func(HI_IO_NAME_GPIO_6, HI_IO_FUNC_GPIO_6_GPIO);
    hi_gpio_set_dir(HI_IO_NAME_GPIO_5, HI_GPIO_DIR_OUT);
    hi_gpio_set_dir(HI_IO_NAME_GPIO_6, HI_GPIO_DIR_OUT);
}

static void left_gpio_forward(void)
{
    left_gpio_io();
    hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_5, HI_GPIO_VALUE1);  /* IB=1 */
    hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_6, HI_GPIO_VALUE0);  /* IA=0 */
}

static void left_gpio_backward(void)
{
    left_gpio_io();
    hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_5, HI_GPIO_VALUE0);  /* IB=0 */
    hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_6, HI_GPIO_VALUE1);  /* IA=1 */
}

void car_backward(void)
{
    hi_u32 ret;
    car_stop();
#if LEFT_GPIO_FALLBACK
    left_gpio_backward();  /* 左轮 GPIO 直驱反转 */
    ret = IoTPwmStart(IOT_PWM_PORT_PWM0, IOT_DUTY1, IOT_FREQ);
    printf("[PWM] PWM0 start: %u\r\n", ret);
#else
    ret = IoTPwmStart(IOT_PWM_PORT_PWM0, IOT_DUTY1, IOT_FREQ);
    printf("[PWM] PWM0 start: %u\r\n", ret);
    ret = IoTPwmStart(IOT_PWM_PORT_PWM3, IOT_DUTY1, IOT_FREQ);
    printf("[PWM] PWM3 start: %u\r\n", ret);
#endif
}

void car_forward(void)
{
    hi_u32 ret;
    car_stop();
#if LEFT_GPIO_FALLBACK
    left_gpio_forward();  /* 左轮 GPIO 直驱正转 */
    ret = IoTPwmStart(IOT_PWM_PORT_PWM1, IOT_DUTY1, IOT_FREQ);
    printf("[PWM] PWM1 start: %u\r\n", ret);
#else
    ret = IoTPwmStart(IOT_PWM_PORT_PWM2, IOT_DUTY1, IOT_FREQ);
    printf("[PWM] PWM2 start: %u\r\n", ret);
    ret = IoTPwmStart(IOT_PWM_PORT_PWM1, IOT_DUTY1, IOT_FREQ);
    printf("[PWM] PWM1 start: %u\r\n", ret);
#endif
}

void car_left(void)
{
    hi_u32 ret;
    car_stop();
    ret = IoTPwmStart(IOT_PWM_PORT_PWM1, IOT_DUTY2, IOT_FREQ);
    printf("[PWM] PWM1 start: %u\r\n", ret);
}

void car_right(void)
{
    hi_u32 ret;
    car_stop();
#if LEFT_GPIO_FALLBACK
    left_gpio_forward();  /* 右转 = 左轮前转, 用 GPIO 直驱 */
    printf("[GPIO] car_right: left wheel GPIO forward\r\n");
#else
    ret = IoTPwmStart(IOT_PWM_PORT_PWM2, IOT_DUTY2, IOT_FREQ);
    printf("[PWM] PWM2 start: %u\r\n", ret);
#endif
}

/* 右轮向后转动 (UDP指令 "night"): 只驱动右轮 PWM0(GPIO9, 后退方向), 左轮不动 */
void car_right_wheel_backward(void)
{
    hi_u32 ret;
    car_stop();
    ret = IoTPwmStart(IOT_PWM_PORT_PWM0, IOT_DUTY1, IOT_FREQ);
    printf("[PWM] PWM0 start: %u\r\n", ret);
}

/* 左轮向前转动 (UDP指令 "leftf"): 只驱动左轮 PWM2(GPIO5, 前进方向), 右轮不动 */
void car_left_wheel_forward(void)
{
    hi_u32 ret;
    car_stop();
#if LEFT_GPIO_FALLBACK
    left_gpio_forward();  /* 左轮 GPIO 直驱正转 */
    printf("[GPIO] leftf: GPIO forward\r\n");
#else
    ret = IoTPwmStart(IOT_PWM_PORT_PWM2, IOT_DUTY1, IOT_FREQ);
    printf("[PWM] PWM2 start: %u\r\n", ret);
#endif
}

/* 左轮向后转动 (UDP指令 "leftb"): 只驱动左轮 PWM3(GPIO6, 后退方向), 右轮不动 */
void car_left_wheel_backward(void)
{
    hi_u32 ret;
    car_stop();
#if LEFT_GPIO_FALLBACK
    left_gpio_backward();  /* 左轮 GPIO 直驱反转 */
    printf("[GPIO] leftb: GPIO backward\r\n");
#else
    ret = IoTPwmStart(IOT_PWM_PORT_PWM3, IOT_DUTY1, IOT_FREQ);
    printf("[PWM] PWM3 start: %u\r\n", ret);
#endif
}

/* 右轮向前转动 (UDP指令 "rightf"): 只驱动右轮 PWM1(GPIO10, 前进方向), 左轮不动 */
void car_right_wheel_forward(void)
{
    hi_u32 ret;
    car_stop();
    ret = IoTPwmStart(IOT_PWM_PORT_PWM1, IOT_DUTY1, IOT_FREQ);
    printf("[PWM] PWM1 start: %u\r\n", ret);
}

/* ---- 手动/测试用: 左轮 GPIO 直驱(绕过PWM), 全速 ----
 * 调用后 GPIO5/6 处于 GPIO 模式; 之后发 stop/run/back 等指令会经
 * car_stop() 自动恢复 PWM 复用. */
void car_left_wheel_forward_gpio(void)
{
    car_stop();
    left_gpio_forward();
    printf("[GPIO] left wheel FORWARD (GPIO直驱, 全速)\r\n");
}

void car_left_wheel_backward_gpio(void)
{
    car_stop();
    left_gpio_backward();
    printf("[GPIO] left wheel BACKWARD (GPIO直驱, 全速)\r\n");
}

/* 左轮 GPIO 软件PWM: 用 GPIO5 位翻转输出 duty% 占空比方波 (~1kHz).
 * 阻塞运行 duration_ms 毫秒后自动停止, 用于速度可调的 GPIO 直驱测试.
 *   duty 100  -> 全速正转; duty 0 -> 停止 */
void car_left_wheel_gpio_pwm(int duty, unsigned int duration_ms)
{
    unsigned int on_us, off_us, i;
    car_stop();

    if (duty <= 0) {
        left_gpio_io();
        hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_5, HI_GPIO_VALUE0);
        hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_6, HI_GPIO_VALUE0);
        return;
    }
    if (duty >= 100) {
        left_gpio_forward();
        usleep(duration_ms * 1000);
        return;
    }
    left_gpio_io();
    on_us = (unsigned int)duty * 10;        /* 周期1ms, 占空比duty% -> on = duty*10us */
    off_us = 1000U - on_us;
    for (i = 0; i < duration_ms; i++) {
        hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_5, HI_GPIO_VALUE1);
        hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_6, HI_GPIO_VALUE0);
        hi_udelay(on_us);
        hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_5, HI_GPIO_VALUE0);
        hi_gpio_set_ouput_val(HI_IO_NAME_GPIO_6, HI_GPIO_VALUE0);
        hi_udelay(off_us);
    }
    printf("[GPIO] left wheel soft-PWM %d%% %ums\r\n", duty, duration_ms);
}

void car_stop(void)
{
    motor_pwm_mux();   /* 先恢复 PWM 复用, 保证后续 PWM 指令可用 */
    IoTPwmStop(IOT_PWM_PORT_PWM0);
    IoTPwmStop(IOT_PWM_PORT_PWM1);
    IoTPwmStop(IOT_PWM_PORT_PWM2);
    IoTPwmStop(IOT_PWM_PORT_PWM3);
}
