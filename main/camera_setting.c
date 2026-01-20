/*
 * @file camera_setting.c
 * @brief 摄像头驱动实现 - 适配 GC2145 传感器
*/

#include "camera_setting.h"
#include "esp_log.h"
#include "esp_system.h"

static const char *TAG = "camera";

static QueueHandle_t xQueueFrameO = NULL;


/**
 * @brief 摄像头数据采集内部分发任务
 */
static void task_process_handler(void *arg)
{
    while (true)
    {
        // 阻塞等待硬件完成一帧采集
        camera_fb_t *frame = esp_camera_fb_get();
        if (frame)
        {
            // 将帧指针推入队列。如果处理任务太慢导致队列满，则丢弃当前帧防止堆积
            if (xQueueSend(xQueueFrameO, &frame, 0) != pdPASS) {
                esp_camera_fb_return(frame);
            }
        }
    }
}

void register_camera(const pixformat_t pixel_format,
                     const framesize_t frame_size,
                     const uint8_t fb_count,
                     const QueueHandle_t frame_o)
{
    ESP_LOGI(TAG, "Initializing %s...", CAMERA_MODULE_NAME);

    camera_config_t config;
    config.ledc_channel = LEDC_CHANNEL_0;
    config.ledc_timer   = LEDC_TIMER_0;
    config.pin_d0       = Y2_GPIO_NUM;
    config.pin_d1       = Y3_GPIO_NUM;
    config.pin_d2       = Y4_GPIO_NUM;
    config.pin_d3       = Y5_GPIO_NUM;
    config.pin_d4       = Y6_GPIO_NUM;
    config.pin_d5       = Y7_GPIO_NUM;
    config.pin_d6       = Y8_GPIO_NUM;
    config.pin_d7       = Y9_GPIO_NUM;
    config.pin_xclk     = XCLK_GPIO_NUM;
    config.pin_pclk     = PCLK_GPIO_NUM;
    config.pin_vsync    = VSYNC_GPIO_NUM;
    config.pin_href     = HREF_GPIO_NUM;
    config.pin_sccb_sda = SIOD_GPIO_NUM;
    config.pin_sccb_scl = SIOC_GPIO_NUM;
    config.pin_pwdn     = PWDN_GPIO_NUM;
    config.pin_reset    = RESET_GPIO_NUM;
    config.xclk_freq_hz = XCLK_FREQ_HZ;
    config.frame_size   = frame_size;
    config.pixel_format = pixel_format;
    
    // 关键：GC2145 不支持硬件 JPEG，必须使用 PSRAM 存放原始 RGB 数据
    // config.grab_mode    = CAMERA_GRAB_WHEN_EMPTY;
    config.grab_mode = CAMERA_GRAB_LATEST; // 核心：AI 任务来“要”数据时，抓取最新的一帧，丢弃旧信号
    config.fb_location  = CAMERA_FB_IN_PSRAM;
    // config.fb_count     = fb_count;
    config.fb_count     = 1;
    config.jpeg_quality = 12; // 仅对 JPEG 格式有效

    // 1. 初始化摄像头硬件
    esp_err_t err = esp_camera_init(&config);
    if (err != ESP_OK)
    {
        ESP_LOGE(TAG, "Camera init failed with error 0x%x", err);
        return;
    }

    // 2. 传感器检查与个性化设置
    sensor_t *s = esp_camera_sensor_get();

    // NOTE: 摄像头传感器 是 GC2145 PID为 PID: 0x2145

    if (s->id.PID == GC2145_PID) {
        ESP_LOGI(TAG, "GC2145 detected. Applying settings...");
        // 如果发现采集出来的画面是倒着的，取消下面这行的注释：
        // s->set_vflip(s, 1); 
        
        // 设置基本画质
        // s->set_brightness(s, 0); // 亮度 (范围 -2 到 2)
        // s->set_contrast(s, 0);   // 对比度
        // s->set_saturation(s, 0);   // 饱和度补偿
    } else {
        ESP_LOGW(TAG, "Other sensor detected (PID: 0x%x)", s->id.PID);
    }
    
    // 3. 关联队列并启动任务
    xQueueFrameO = frame_o;

    // 任务名使用宏定义的模块名，分配在 Core 1
    xTaskCreatePinnedToCore(task_process_handler, CAMERA_MODULE_NAME, 3 * 1024, NULL, 5, NULL, 1);
}
