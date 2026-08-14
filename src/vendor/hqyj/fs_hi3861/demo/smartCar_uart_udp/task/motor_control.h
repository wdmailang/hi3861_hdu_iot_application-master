#ifndef MOTOR_CONTROL_H
#define MOTOR_CONTROL_H

void GA12N20Init(void);
void car_forward(void);
void car_backward(void);
void car_left(void);
void car_right(void);
void car_left_wheel_forward(void);
void car_left_wheel_backward(void);
void car_right_wheel_forward(void);
void car_right_wheel_backward(void);
void car_stop(void);

/* 左轮 GPIO 直驱 (绕过硬件PWM通道), 见 motor_control.c 注释 */
void car_left_wheel_forward_gpio(void);
void car_left_wheel_backward_gpio(void);
void car_left_wheel_gpio_pwm(int duty, unsigned int duration_ms);

#endif
