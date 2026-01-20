#include <stdio.h>
#include <list>
#include <vector>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "freertos/queue.h"
#include "esp_log.h"
#include "esp_camera.h"

// AI 模型头文件
#include "camera_setting.h"
#include "human_face_detect_msr01.hpp" 
// 换成这个支持关键点的检测器
#include "human_face_detect_mnp01.hpp"
#include "face_recognition_112_v1_s8.hpp" 
#include "dl_detect_define.hpp"

static const char *TAG = "main_app";
QueueHandle_t xQueueFrame = NULL;

void ai_detection_task(void *pvParameters)
{
    camera_fb_t *frame = NULL;
    
    // 第一步：粗检 (找框)
    HumanFaceDetectMSR01 detector_msr(0.3F, 0.3F, 10, 0.3F);
    // 第二步：精检 (找关键点)
    HumanFaceDetectMNP01 detector_mnp(0.3F, 0.3F, 10);
    
    // 识别器
    FaceRecognition112V1S8 recognizer;
    recognizer.set_thresh(0.65f);

    bool has_enrolled = false;

    while (1)
    {
        vTaskDelay(pdMS_TO_TICKS(100)); 

        if (xQueueReceive(xQueueFrame, &frame, portMAX_DELAY))
        {
            std::vector<int> img_shape = {(int)frame->height, (int)frame->width, 3};

            // 1. MSR01 先跑出初步结果 (candidates)
            std::list<dl::detect::result_t> &msr_results = detector_msr.infer((uint16_t *)frame->buf, img_shape);

            if (!msr_results.empty())
            {
                // 2. MNP01 紧接着在 msr_results 的基础上“精加工”出关键点
                // 注意：MNP01 会修改 msr_results 里的数据，填入关键点
                std::list<dl::detect::result_t> &final_results = detector_mnp.infer((uint16_t *)frame->buf, img_shape, msr_results);

                if (!final_results.empty())
                {
                    auto &res = final_results.front();

                    // 此时 res.keypoint 应该就是 10 个值了！
                    if (res.score > 0.60f && res.keypoint.size() == 10) 
                    {
                        if (!has_enrolled)
                        {
                            int new_id = recognizer.enroll_id((uint16_t *)frame->buf, img_shape, res.keypoint, "Admin");
                            if (new_id >= 0) {
                                has_enrolled = true;
                                ESP_LOGW(TAG, ">>> [SUCCESS] ID %d Enrolled!", new_id);
                            }
                        }
                        else
                        {
                            face_info_t info = recognizer.recognize((uint16_t *)frame->buf, img_shape, res.keypoint);
                            if (info.id >= 0) {
                                ESP_LOGW(TAG, ">>> [MATCH] ID: %d, Sim: %.2f", info.id, info.similarity);
                            } else {
                                ESP_LOGE(TAG, ">>> [UNKNOWN] Sim: %.2f", info.similarity);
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
    // 1. 创建队列
    xQueueFrame = xQueueCreate(1, sizeof(camera_fb_t *));

    // 2. 初始化摄像头 (RGB565, QVGA)
    register_camera(PIXFORMAT_RGB565, FRAMESIZE_QVGA, 1, xQueueFrame);

    // 3. 创建 AI 任务 (识别模型计算量大，栈空间给到 8KB 比较稳)
    xTaskCreatePinnedToCore(ai_detection_task, "ai_task", 8192, NULL, 5, NULL, 0);

    ESP_LOGI(TAG, "System Integrated Successfully.");
}