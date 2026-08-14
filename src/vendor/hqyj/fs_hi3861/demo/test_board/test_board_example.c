/*
 * Hi3861 SSD1306 OLED 翻页显示程序
 * 按键1：翻到左边（上一页）
 * 按键2：翻到右边（下一页）
 */

#include <stdio.h>
#include <unistd.h>
#include <string.h>
#include "ohos_init.h"
#include "cmsis_os2.h"
#include "hal_bsp_ssd1306.h"
#include "hi_gpio.h"
#include "hi_io.h"
#include "lwip/sockets.h"

#define TASK_STACK_SIZE (1024 * 4)
#define UDP_TASK_STACK_SIZE (1024 * 4)
#define OLED_UDP_PORT 8888
#define MAX_PAGES 4  // 总共4页

/* 按键引脚定义 */
#define KEY1_GPIO_PIN  HI_GPIO_IDX_5   // 按键1：翻到左边（上一页）
#define KEY2_GPIO_PIN  HI_GPIO_IDX_6   // 按键2：翻到右边（下一页）

/* 按键状态 */
typedef enum {
    KEY_NONE = 0,
    KEY1_PRESSED,
    KEY2_PRESSED
} KeyState;

/* 页面内容结构 */
typedef struct {
    char *title;      // 标题
    char *content1;   // 第一行内容
    char *content2;   // 第二行内容
    char *content3;   // 第三行内容
} PageContent;

/* 定义4个页面的内容 */
static PageContent pages[MAX_PAGES] = {
    {
        .title = "=== Page 1 ===",
        .content1 = "Hello World!",
        .content2 = "Welcome to",
        .content3 = "Hi3861 OLED"
    },
    {
        .title = "=== Page 2 ===",
        .content1 = "Key1: Left",
        .content2 = "Key2: Right",
        .content3 = "Press to flip"
    },
    {
        .title = "=== Page 3 ===",
        .content1 = "OLED Display",
        .content2 = "128x64 Pixels",
        .content3 = "SSD1306 Driver"
    },
    {
        .title = "=== Page 4 ===",
        .content1 = "Goodbye!",
        .content2 = "See You Next",
        .content3 = "Time!"
    }
};

static int current_page = 0;  // 当前页码 (0-3)

/* 函数声明 */
static int oled_ready = 0;
static osMutexId_t oled_mutex;

static void update_display(int page_index);

static void change_page(int step)
{
    if (oled_ready == 0) {
        return;
    }

    osMutexAcquire(oled_mutex, osWaitForever);
    current_page = (current_page + step + MAX_PAGES) % MAX_PAGES;
    update_display(current_page);
    osMutexRelease(oled_mutex);
    printf("Display page %d\n", current_page + 1);
}

/* 按键初始化 */
static void key_init(void)
{
    /* 配置按键GPIO为输入模式 */
    hi_io_set_func(KEY1_GPIO_PIN, HI_IO_FUNC_GPIO_5_GPIO);
    hi_gpio_set_dir(KEY1_GPIO_PIN, HI_GPIO_DIR_IN);
    
    hi_io_set_func(KEY2_GPIO_PIN, HI_IO_FUNC_GPIO_6_GPIO);
    hi_gpio_set_dir(KEY2_GPIO_PIN, HI_GPIO_DIR_IN);
    
    /* 使能内部上拉电阻 */
    hi_io_set_pull(KEY1_GPIO_PIN, HI_IO_PULL_UP);
    hi_io_set_pull(KEY2_GPIO_PIN, HI_IO_PULL_UP);
    
    printf("Keys initialized\n");
}

/* 读取按键状态 */
static KeyState read_key(void)
{
    hi_u32 key1_value = HI_GPIO_VALUE1;
    hi_u32 key2_value = HI_GPIO_VALUE1;
    
    hi_gpio_get_input_val(KEY1_GPIO_PIN, &key1_value);
    hi_gpio_get_input_val(KEY2_GPIO_PIN, &key2_value);
    
    if (key1_value == HI_GPIO_VALUE0) {
        return KEY1_PRESSED;
    }
    
    if (key2_value == HI_GPIO_VALUE0) {
        return KEY2_PRESSED;
    }
    
    return KEY_NONE;
}

/* 更新OLED显示内容 - 根据页码显示不同内容 */
static void update_display(int page_index)
{
    char display_buf[30];
    
    /* 清屏 */
    SSD1306_CLS();
    
    /* 显示页码和标题（第0行） */
    sprintf(display_buf, "%s", pages[page_index].title);
    SSD1306_ShowStr(0, 0, (unsigned char *)display_buf, TEXT_SIZE_8);
    
    /* 显示分隔线（第1行） */
    SSD1306_ShowStr(0, 1, (unsigned char *)"----------------", TEXT_SIZE_8);
    
    /* 显示内容（第2-4行） */
    SSD1306_ShowStr(0, 2, (unsigned char *)pages[page_index].content1, TEXT_SIZE_8);
    SSD1306_ShowStr(0, 3, (unsigned char *)pages[page_index].content2, TEXT_SIZE_8);
    SSD1306_ShowStr(0, 4, (unsigned char *)pages[page_index].content3, TEXT_SIZE_8);
    
    /* 显示翻页提示（第6行） */
    sprintf(display_buf, "Page %d/%d", page_index + 1, MAX_PAGES);
    SSD1306_ShowStr(0, 6, (unsigned char *)display_buf, TEXT_SIZE_8);
    
    /* 显示按键提示（第7行） */
    SSD1306_ShowStr(0, 7, (unsigned char *)"<Key1  Key2>", TEXT_SIZE_8);
}

/* 处理按键事件 - 翻页功能 */
static void handle_key_event(KeyState key)
{
    switch (key) {
        case KEY1_PRESSED:
            change_page(-1);
            return;
            /* 按键1：翻到左边（上一页） */
            current_page--;
            if (current_page < 0) {
                current_page = MAX_PAGES - 1;  // 循环到最后一页
            }
            update_display(current_page);
            printf("Flip left to page %d\n", current_page + 1);
            break;
            
        case KEY2_PRESSED:
            change_page(1);
            return;
            /* 按键2：翻到右边（下一页） */
            current_page++;
            if (current_page >= MAX_PAGES) {
                current_page = 0;  // 循环到第一页
            }
            update_display(current_page);
            printf("Flip right to page %d\n", current_page + 1);
            break;
            
        case KEY_NONE:
        default:
            break;
    }
}

/* OLED 显示任务 */
static void oled_display_task(void)
{
    KeyState key_state = KEY_NONE;
    
    printf("OLED Page Flip Demo start\n");
    
    /* 1. 初始化 OLED */
    if (SSD1306_Init() != 0) {
        printf("OLED init failed!\n");
        return;
    }
    
    /* 2. 初始化按键 */
    key_init();
    
    /* 3. 显示第一页 */
    update_display(0);
    oled_ready = 1;
    printf("OLED display initialized, showing page 1\n");
    
    /* 4. 主循环：按键检测 */
    while (1) {
        key_state = read_key();
        
        if (key_state != KEY_NONE) {
            handle_key_event(key_state);
            
            /* 等待按键释放 */
            while (read_key() != KEY_NONE) {
                usleep(10000);
            }
        }
        
        usleep(10000);
    }
}

/* 启动入口 */
static void udp_control_task(void)
{
    int socket_fd;
    int received;
    char command[16];
    struct sockaddr_in local_addr = {0};
    struct sockaddr_in peer_addr = {0};
    socklen_t peer_len = sizeof(peer_addr);

    sleep(5);
    socket_fd = socket(AF_INET, SOCK_DGRAM, 0);
    if (socket_fd < 0) {
        printf("UDP socket create failed\n");
        return;
    }

    local_addr.sin_family = AF_INET;
    local_addr.sin_addr.s_addr = htonl(INADDR_ANY);
    local_addr.sin_port = htons(OLED_UDP_PORT);
    if (bind(socket_fd, (struct sockaddr *)&local_addr, sizeof(local_addr)) < 0) {
        printf("UDP bind port %d failed\n", OLED_UDP_PORT);
        closesocket(socket_fd);
        return;
    }
    printf("UDP display control ready: port %d\n", OLED_UDP_PORT);

    while (1) {
        received = recvfrom(socket_fd, command, sizeof(command) - 1, 0,
                            (struct sockaddr *)&peer_addr, &peer_len);
        if (received <= 0) {
            continue;
        }
        command[received] = '\0';
        if (strncmp(command, "next", 4) == 0) {
            change_page(1);
        } else if (strncmp(command, "prev", 4) == 0) {
            change_page(-1);
        } else {
            sendto(socket_fd, "Use: next or prev\n", 18, 0,
                   (struct sockaddr *)&peer_addr, peer_len);
            continue;
        }
        snprintf(command, sizeof(command), "page %d\n", current_page + 1);
        sendto(socket_fd, command, strlen(command), 0,
               (struct sockaddr *)&peer_addr, peer_len);
    }
}

static void oled_example(void)
{
    oled_mutex = osMutexNew(NULL);
    osThreadAttr_t attr = {
        .name = "oled_display",
        .attr_bits = 0,
        .cb_mem = NULL,
        .cb_size = 0,
        .stack_mem = NULL,
        .stack_size = TASK_STACK_SIZE,
        .priority = osPriorityNormal,
    };
    osThreadNew((osThreadFunc_t)oled_display_task, NULL, &attr);

    attr.name = "udp_control";
    attr.stack_size = UDP_TASK_STACK_SIZE;
    osThreadNew((osThreadFunc_t)udp_control_task, NULL, &attr);
}

SYS_RUN(oled_example);
