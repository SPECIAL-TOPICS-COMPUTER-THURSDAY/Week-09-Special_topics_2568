#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"

// กำหนดค่าคงที่
#define LED1_GPIO GPIO_NUM_2
#define LED2_GPIO GPIO_NUM_4  
#define LED3_GPIO GPIO_NUM_5
#define NUM_LEDS 3

#define BLINK_PERIOD 300          // 300ms สำหรับการเคลื่อนที่ที่เร็วขึ้น

// Array เก็บ GPIO pins สำหรับ LED ทั้ง 3 ดวง
static const gpio_num_t led_pins[NUM_LEDS] = {LED1_GPIO, LED2_GPIO, LED3_GPIO};

static const char *TAG = "KNIGHT_RIDER";

/**
 * @brief กำหนดค่าเริ่มต้นสำหรับ GPIO สำหรับ LED 3 ดวง
 */
void led_init(void) {
    ESP_LOGI(TAG, "Initializing LEDs on GPIO %d, %d, %d", LED1_GPIO, LED2_GPIO, LED3_GPIO);
    
    // 1️⃣ สร้าง GPIO configuration structure
    gpio_config_t io_conf = {0};
    
    // 2️⃣ กำหนด pin ที่ต้องการใช้ (bit mask สำหรับ 3 pins)
    io_conf.pin_bit_mask = (1ULL << LED1_GPIO) | (1ULL << LED2_GPIO) | (1ULL << LED3_GPIO);
    
    // 3️⃣ กำหนดเป็น output mode
    io_conf.mode = GPIO_MODE_OUTPUT;
    
    // 4️⃣ ปิด pull-up/pull-down (ไม่จำเป็นสำหรับ output)
    io_conf.pull_up_en = GPIO_PULLUP_DISABLE;
    io_conf.pull_down_en = GPIO_PULLDOWN_DISABLE;
    
    // 5️⃣ ปิด interrupt (ไม่ใช้ในการควบคุม LED)
    io_conf.intr_type = GPIO_INTR_DISABLE;
    
    // 6️⃣ Apply configuration
    ESP_ERROR_CHECK(gpio_config(&io_conf));
    
    // 7️⃣ Set initial state (All LEDs OFF)
    gpio_set_level(LED1_GPIO, 0);
    gpio_set_level(LED2_GPIO, 0);
    gpio_set_level(LED3_GPIO, 0);
    
    ESP_LOGI(TAG, "All LEDs initialization completed");
}

/**
 * @brief ปิด LED ทุกดวง
 */
void led_all_off(void) {
    for (int i = 0; i < NUM_LEDS; i++) {
        gpio_set_level(led_pins[i], 0);
    }
}

/**
 * @brief เปิด LED เฉพาะดวงที่ระบุ และปิดดวงอื่น
 * @param led_index: index ของ LED ที่ต้องการเปิด (0-2)
 */
void led_set_single(int led_index) {
    // ปิด LED ทุกดวงก่อน
    led_all_off();
    
    // เปิดเฉพาะ LED ที่ต้องการ
    if (led_index >= 0 && led_index < NUM_LEDS) {
        gpio_set_level(led_pins[led_index], 1);
        ESP_LOGI(TAG, "LED %d (GPIO %d) ON", led_index + 1, led_pins[led_index]);
    }
}

/**
 * @brief Task สำหรับเอฟเฟค Knight Rider (LED เคลื่อนที่ไปมา)
 */
void knight_rider_task(void *pvParameters) {
    int current_led = 0;        // LED ปัจจุบันที่เปิด (0-2)
    int direction = 1;          // ทิศทาง: 1 = ไปข้างหน้า, -1 = ย้อนกลับ
    
    while (1) {
        // เปิด LED ดวงปัจจุบัน
        led_set_single(current_led);
        
        // หน่วงเวลา
        vTaskDelay(pdMS_TO_TICKS(BLINK_PERIOD));
        
        // คำนวณ LED ดวงถัดไป
        current_led += direction;
        
        // ตรวจสอบขอบเขตและเปลี่ยนทิศทาง
        if (current_led >= NUM_LEDS - 1) {
            current_led = NUM_LEDS - 1;
            direction = -1;  // เปลี่ยนเป็นย้อนกลับ
            ESP_LOGI(TAG, "Direction: Backward");
        } else if (current_led <= 0) {
            current_led = 0;
            direction = 1;   // เปลี่ยนเป็นไปข้างหน้า
            ESP_LOGI(TAG, "Direction: Forward");
        }
    }
}

/**
 * @brief Main application entry point
 */
void app_main(void) {
    ESP_LOGI(TAG, "ESP32 Knight Rider LED Effect Started");
    
    // Initialize LEDs
    led_init();
    
    // เริ่มต้นด้วยการปิด LED ทุกดวง
    led_all_off();
    
    // Create Knight Rider task
    xTaskCreate(
        knight_rider_task,       // Function pointer
        "knight_rider_task",     // Task name
        2048,                    // Stack size (bytes)
        NULL,                    // Parameters
        5,                       // Priority
        NULL                     // Task handle
    );
    
    ESP_LOGI(TAG, "Knight Rider task created - LED moving effect started!");
}