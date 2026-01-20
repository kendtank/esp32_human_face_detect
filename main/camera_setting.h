/**
 * @file camera_setting.h
 * @brief 基于 ESP32-S3-EYE 开发板的摄像头驱动封装
 */

#pragma once

#include "freertos/FreeRTOS.h"
#include "freertos/queue.h"
#include "esp_camera.h"

/* -------------------------------------------------------------------------- */
/* 硬件引脚定义 (ESP-S3-EYE)                         */
/* -------------------------------------------------------------------------- */

/** @brief 模块名称标识 */
#define CAMERA_MODULE_NAME "ESP-S3-EYE"

/** @brief 电源控制与复位引脚 (S3-EYE 模组内部拉死，无需 GPIO 控制) */
#define PWDN_GPIO_NUM      -1
#define RESET_GPIO_NUM     -1

/** @brief 摄像头时钟与通信引脚 */
#define XCLK_GPIO_NUM      15   /**< 外部参考时钟 */
#define SIOD_GPIO_NUM       4   /**< SCCB 数据线 (I2C SDA) */
#define SIOC_GPIO_NUM       5   /**< SCCB 时钟线 (I2C SCL) */

/** @brief 数据同步引脚 */
#define VSYNC_GPIO_NUM      6   /**< 帧同步：标志一帧图像的开始/结束 */
#define HREF_GPIO_NUM       7   /**< 行同步：标志一行数据的有效性 */
#define PCLK_GPIO_NUM      13   /**< 像素时钟：每个脉冲传输 1-2 字节数据 */

/** @brief 8位数据位引脚 (D2-D9) */
#define Y2_GPIO_NUM        11
#define Y3_GPIO_NUM         9
#define Y4_GPIO_NUM         8
#define Y5_GPIO_NUM        10
#define Y6_GPIO_NUM        12
#define Y7_GPIO_NUM        18
#define Y8_GPIO_NUM        17
#define Y9_GPIO_NUM        16

/** @brief XCLK 频率设置：通常 15MHz-20MHz，影响采集帧率 */
#define XCLK_FREQ_HZ       15000000

#ifdef __cplusplus
extern "C"
{
#endif

/**
 * @brief 注册并启动摄像头采集任务
 * * @note 该函数会完成硬件初始化并创建一个名为 "camera" 的 FreeRTOS 任务
 * * @param pixel_fromat  图像输出格式。AI 检测建议使用:
 * - PIXFORMAT_RGB565 (16bit/像素，算法易读)
 * - PIXFORMAT_GRAYSCALE (8bit/像素，速度最快)
 * @param frame_size    图像分辨率。常用选项:
 * - FRAMESIZE_QVGA (320x240, 内存压力小)
 * - FRAMESIZE_VGA  (640x480, 清晰度较高)
 * @param fb_count      帧缓冲区数量。
 * - 1: 节省内存，适合静态检查
 * - 2: 开启 DMA 双缓冲，采集速度更快
 * @param frame_o       输出队列句柄。采集到的图像帧指针 (camera_fb_t *) 将被推入此队列
 */
void register_camera(const pixformat_t pixel_fromat,
                     const framesize_t frame_size,
                     const uint8_t fb_count,
                     const QueueHandle_t frame_o);

#ifdef __cplusplus
}
#endif