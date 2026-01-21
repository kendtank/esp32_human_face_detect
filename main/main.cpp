#include <stdio.h>
#include <list>
#include <vector>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_camera.h"
#include "esp_timer.h"       // 引入计时器
// #include "img_converters.h"  // 引入图像转换（压缩）

// AI 模型头文件
#include "camera_setting.h"
#include "human_face_detect_msr01.hpp" 
#include "human_face_detect_mnp01.hpp"
#include "face_recognition_112_v1_s8.hpp" 
#include "dl_detect_define.hpp"

#include "webp/encode.h"  // 必须引入

static const char *TAG = "main_app";
QueueHandle_t xQueueFrame = NULL;



void ai_detection_task(void *pvParameters)
{
    camera_fb_t *frame = NULL;
    HumanFaceDetectMSR01 detector_msr(0.3F, 0.3F, 10, 0.3F);
    HumanFaceDetectMNP01 detector_mnp(0.3F, 0.3F, 10);
    FaceRecognition112V1S8 recognizer;
    recognizer.set_thresh(0.60f);

    bool has_enrolled = false;

    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(10)); 

        if (xQueueReceive(xQueueFrame, &frame, portMAX_DELAY))
        {
            // 记录总起始时间
            int64_t t_start = esp_timer_get_time();
            std::vector<int> img_shape = {(int)frame->height, (int)frame->width, 3};

            // 1. 检测
            int64_t t1 = esp_timer_get_time();
            std::list<dl::detect::result_t> &msr_results = detector_msr.infer((uint16_t *)frame->buf, img_shape);
            int64_t t_detect = (esp_timer_get_time() - t1) / 1000;

            if (!msr_results.empty())
            {
                // 2. 对齐
                int64_t t2 = esp_timer_get_time();
                std::list<dl::detect::result_t> &final_results = detector_mnp.infer((uint16_t *)frame->buf, img_shape, msr_results);
                int64_t t_align = (esp_timer_get_time() - t2) / 1000;

                if (!final_results.empty())
                {
                    auto &res = final_results.front();

                    if (res.score > 0.60f && res.keypoint.size() == 10) 
                    {
                        if (!has_enrolled)
                        {
                            // 录入逻辑（简单处理，不打印耗时）
                            recognizer.enroll_id((uint16_t *)frame->buf, img_shape, res.keypoint, "Admin");
                            has_enrolled = true;
                            ESP_LOGW(TAG, ">>> Admin Enrolled.");
                        }
                        else
                        {
                            // 3. 识别
                            int64_t t3 = esp_timer_get_time();
                            face_info_t info = recognizer.recognize((uint16_t *)frame->buf, img_shape, res.keypoint);
                            int64_t t_recog = (esp_timer_get_time() - t3) / 1000;

                            // --- 仅在满足匹配阈值（识别成功）时处理 ---
                            if (info.id >= 0) 
                            {
                                // --- 1. 准备数据转换 ---
                                int64_t t4 = esp_timer_get_time();
                                int w = frame->width;
                                int h = frame->height;
                                size_t raw_size = w * h * 2; // RGB565 原始大小 (614400 字节)

                                // 分配临时 RGB888 空间（640*480*3 约 921KB，建议在 PSRAM 分配）
                                uint8_t *rgb888_buf = (uint8_t *)heap_caps_malloc(w * h * 3, MALLOC_CAP_SPIRAM);
                                
                                if (rgb888_buf) {
                                    // --- 2. RGB565 转 RGB888 (WebP 编码器的输入需求) ---
                                    uint16_t *src = (uint16_t *)frame->buf;
                                    for (int i = 0; i < w * h; i++) {
                                        uint16_t pixel = src[i];
                                        rgb888_buf[i * 3 + 0] = (pixel >> 8) & 0xF8; // R
                                        rgb888_buf[i * 3 + 1] = (pixel >> 3) & 0xFC; // G
                                        rgb888_buf[i * 3 + 2] = (pixel << 3) & 0xF8; // B
                                    }

                                    // --- 3. WebP 极致原图压缩 ---
                                    uint8_t *webp_buf = NULL; 
                                    float webp_quality = 30.0f; // 极致压缩设为 30 左右，画质远超同体积 JPEG
                                    
                                    // 调用 WebP 编码接口
                                    size_t webp_size = WebPEncodeRGB(rgb888_buf, w, h, w * 3, webp_quality, &webp_buf);
                                    int64_t t_compress = (esp_timer_get_time() - t4) / 1000;

                                    if (webp_size > 0) {
                                        ESP_LOGW(TAG, "================ [ MATCH SUCCESS - WEBP ] ================");
                                        ESP_LOGW(TAG, "ID: %d | Sim: %.2f", info.id, info.similarity);
                                        
                                        // 打印对比：原始 RGB565 vs 压缩后的 WebP 数据包
                                        float ratio = (float)webp_size / raw_size * 100.0f;
                                        ESP_LOGW(TAG, "Raw (RGB565): %d bytes | WebP Data: %d bytes (%.2f%%)", raw_size, webp_size, ratio);
                                        
                                        ESP_LOGI(TAG, "Performance: Detect %lldms, Align %lldms, Recog %lldms, WebP_Enc %lldms", 
                                                t_detect, t_align, t_recog, t_compress);
                                        ESP_LOGW(TAG, "==========================================================");

                                        // 这里对接蓝牙发送函数：bluetooth_send(webp_buf, webp_size);
                                        
                                        // 释放 WebP 内部生成的二进制流
                                        WebPFree(webp_buf); 
                                    }
                                    heap_caps_free(rgb888_buf); // 释放临时 RGB888 缓冲区
                                }
                            }
                            else
                            {
                                ESP_LOGW(TAG, ">>> Unknown Face.");
                            }
                        }
                    }
                }
            }
            esp_camera_fb_return(frame);
        }
    }
}

extern "C" void app_main(void)
{
    xQueueFrame = xQueueCreate(1, sizeof(camera_fb_t *));
    register_camera(PIXFORMAT_RGB565, FRAMESIZE_QVGA, 1, xQueueFrame);  // 320 x 240
    // register_camera(PIXFORMAT_RGB565, FRAMESIZE_VGA, 1, xQueueFrame);  // 640 x 480

    // 提示：因为加入了耗时日志和图像处理，建议栈空间给到 10KB
    xTaskCreatePinnedToCore(ai_detection_task, "ai_task", 10 * 1024, NULL, 5, NULL, 0);

    ESP_LOGI(TAG, "System Integrated with Profiling & Compression Test.");
}