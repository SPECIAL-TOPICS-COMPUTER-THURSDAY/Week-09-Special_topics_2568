#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"

// กำหนดค่าคงที่
#define LED1_GPIO GPIO_NUM_2       // Bit 2 (MSB - Most Significant Bit)
#define LED2_GPIO GPIO_NUM_4       // Bit 1 (Middle Bit)  
#define LED3_GPIO GPIO_NUM_5       // Bit 0 (LSB - Least Significant Bit)

#define BLINK_PERIOD 1000          // 1 วินาที (1000ms)

static const char *TAG = "BINARY_COUNTER";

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
 * @brief แสดงเลขฐาน 2 บน LED ทั้ง 3 ดวง (แก้ไขการแมป bit)
 * @param number: เลขที่ต้องการแสดง (0-7)
 *                LED1 = Bit 2 (MSB) - ซ้ายสุด
 *                LED2 = Bit 1 (Middle) - กลาง
 *                LED3 = Bit 0 (LSB) - ขวาสุด
 */
void binary_display(int number) {
    // ตรวจสอบว่าเลขอยู่ในช่วง 0-7
    if (number < 0 || number > 7) {
        ESP_LOGW(TAG, "Invalid number: %d. Should be 0-7", number);
        return;
    }
    
    // แยก bit แต่ละตำแหน่ง (สลับการแมป)
    int bit0 = number & 0x01;         // Bit 0 (LSB) - LED3 (ขวาสุด)
    int bit1 = (number >> 1) & 0x01; // Bit 1 - LED2 (กลาง)  
    int bit2 = (number >> 2) & 0x01; // Bit 2 (MSB) - LED1 (ซ้ายสุด)
    
    // ตั้งค่า LED ตาม bit (แมปใหม่)
    gpio_set_level(LED1_GPIO, bit2);  // LED1 = MSB (ซ้ายสุด)
    gpio_set_level(LED2_GPIO, bit1);  // LED2 = Middle (กลาง)
    gpio_set_level(LED3_GPIO, bit0);  // LED3 = LSB (ขวาสุด)
    
    // แสดง log (แสดงในลำดับ LED1 LED2 LED3)
    ESP_LOGI(TAG, "Binary: %d%d%d (Decimal: %d) [LED1 LED2 LED3]", bit2, bit1, bit0, number);
}

/**
 * @brief Task สำหรับนับเลขฐาน 2 (Binary Counter)
 * จาก 000 (0) ถึง 111 (7) แล้ววนซ้ำ
 */
void binary_counter_task(void *pvParameters) {
    int counter = 0;  // เริ่มต้นที่ 0 (000 ในฐาน 2)
    
    ESP_LOGI(TAG, "Binary Counter Started - Counting from 000 to 111");
    
    while (1) {
        // แสดงเลขฐาน 2 บน LED
        binary_display(counter);
        
        // หน่วงเวลา 1 วินาที
        vTaskDelay(pdMS_TO_TICKS(BLINK_PERIOD));
        
        // เพิ่มตัวนับ และวนกลับเมื่อถึง 8
        counter++;
        if (counter > 7) {  // เมื่อเกิน 111 (7)
            counter = 0;    // กลับไป 000 (0)
            ESP_LOGI(TAG, "Counter reset to 000");
        }
    }
}

/**
 * @brief Main application entry point
 */
void app_main(void) {
    ESP_LOGI(TAG, "ESP32 Binary Counter Demo Started");
    ESP_LOGI(TAG, "LED Mapping: LED1(GPIO2)=MSB, LED2(GPIO4)=Middle, LED3(GPIO5)=LSB");
    ESP_LOGI(TAG, "Display Order: LED1 LED2 LED3 (Left to Right)");
    
    // Initialize LEDs
    led_init();
    
    // Create Binary Counter task
    xTaskCreate(
        binary_counter_task,     // Function pointer
        "binary_counter_task",   // Task name
        2048,                    // Stack size (bytes)
        NULL,                    // Parameters
        5,                       // Priority
        NULL                     // Task handle
    );
    
    ESP_LOGI(TAG, "Binary Counter task created - Counting 000 to 111!");
}