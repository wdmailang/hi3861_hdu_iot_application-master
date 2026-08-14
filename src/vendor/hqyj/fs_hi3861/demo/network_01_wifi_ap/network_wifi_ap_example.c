/*
 * Copyright (c) 2023 Beijing HuaQing YuanJian Education Technology Co., Ltd
 *
 * Licensed under the Apache License, Version 2.0
 */


#include <stdio.h>
#include <unistd.h>
#include <string.h>

#include "ohos_init.h"
#include "cmsis_os2.h"


// WiFi
#include "hal_bsp_wifi.h"
#include "wifi_device.h"


#define TASK_STACK_SIZE (1024*10)
#define TASK_DELAY_TIME 3


osThreadId_t Task1_ID;

/***********************
 * WiFi热点连接回调
 ***********************/


static void connectingWiFihotspotsCallback(StationInfo *info)
{

    if(info==NULL)
    {
        printf("HotspotStaJoin info null\r\n");
    }
    else
    {
        printf("New device join hotspot\r\n");
    }

}




static void disconnectWiFihotspotsCallback(StationInfo *info)
{

    if(info==NULL)
    {
        printf("HotspotStaLeave info null\r\n");
    }
    else
    {

        printf(
        "Leave MAC:%02X:%02X:%02X:%02X:%02X:%02X reason:%d\r\n",
        info->macAddress[0],
        info->macAddress[1],
        info->macAddress[2],
        info->macAddress[3],
        info->macAddress[4],
        info->macAddress[5],
        info->disconnectedReason
        );

    }

}




static void changeWiFiHotspotStateCallback(int state)
{

    printf(
    "Hotspot state:%d\r\n",
    state
    );


    if(state==WIFI_HOTSPOT_ACTIVE)
    {
        printf("wifi hotspot active\r\n");
    }
    else
    {
        printf("wifi hotspot inactive\r\n");
    }

}



/***********************
 * WiFi任务
 ***********************/

void WifiTask(void)
{


    WifiErrorCode result;



    WifiEvent wifiEvent={0};



    wifiEvent.OnHotspotStaJoin =
        connectingWiFihotspotsCallback;


    wifiEvent.OnHotspotStaLeave =
        disconnectWiFihotspotsCallback;


    wifiEvent.OnHotspotStateChanged =
        changeWiFiHotspotStateCallback;



    result=
    RegisterWifiEvent(&wifiEvent);



    if(result!=WIFI_SUCCESS)
    {

        printf(
        "Register wifi event failed\r\n"
        );

        return;

    }



    sleep(1);



    /*
     * 创建热点
     */
    result=
    WiFi_createHotspots(
        "FS_Hi3861_AP",
        "fs123456"
    );



    if(result!=WIFI_SUCCESS)
    {
        printf(
        "create hotspot failed\r\n"
        );
    }
    else
    {
        printf(
        "Hotspot created\r\n"
        );
    }



    while(1)
    {

        sleep(TASK_DELAY_TIME);

    }

}



/***********************
 * WiFi启动
 ***********************/

void Wifi_Start(void)
{


    osThreadAttr_t options;


    options.name="wifi_task";
    options.attr_bits=0;
    options.cb_mem=NULL;
    options.cb_size=0;
    options.stack_mem=NULL;
    options.stack_size=TASK_STACK_SIZE;
    options.priority=osPriorityNormal;



    Task1_ID=
    osThreadNew(
        (osThreadFunc_t)WifiTask,
        NULL,
        &options
    );



    if(Task1_ID!=NULL)
    {
        printf(
        "Wifi task create OK\r\n"
        );
    }


}



/***********************
 * 主入口
 ***********************/

void WifiApExampleEntry(void)
{
    printf("Hi3861 START\r\n");
    Wifi_Start();
}

SYS_RUN(WifiApExampleEntry);
