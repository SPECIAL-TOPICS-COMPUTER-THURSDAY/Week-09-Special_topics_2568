#include <stdio.h>
#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/gpio.h"
#include "esp_log.h"
#include "esp_random.h"

// กำหนดค่าคงที่
#define LED1_GPIO GPIO_NUM_2
#define LED2_GPIO GPIO_NUM_4  
#define LED3_GPIO GPIO_NUM_5
#define NUM_LEDS 3

#define MIN_DELAY 200          // ความเร็วต่ำสุด (200ms)
#define MAX_DELAY 2000         // ความเร็วสูงสุด (2000ms)

// Array เก็บ GPIO pins 
static const gpio_num_t led_pins[NUM_LEDS] = {LED1_GPIO, LED2_GPIO, LED3_GPIO};
static const char *led_names[NUM_LEDS] = {"LED1", "LED2", "LED3"};

static const char *TAG = "RANDOM_BLINK";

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
 * @brief สุ่มสถานะของ LED ทั้ง 3 ดวงแยกกัน
 */
void random_led_control(void) {
    for (int i = 0; i < NUM_LEDS; i++) {
        // สุ่มสถานะ LED (0 หรือ 1)
        int random_state = esp_random() % 2;
        
        // ตั้งค่า LED
        gpio_set_level(led_pins[i], random_state);
        
        ESP_LOGI(TAG, "%s (GPIO %d): %s", 
                led_names[i], 
                led_pins[i], 
                random_state ? "ON" : "OFF");
    }
}

/**
 * @brief สุ่มเวลาหน่วงระหว่าง MIN_DELAY ถึง MAX_DELAY
 * @return เวลาหน่วงในหน่วย milliseconds
 */
uint32_t get_random_delay(void) {
    uint32_t random_delay = (esp_random() % (MAX_DELAY - MIN_DELAY + 1)) + MIN_DELAY;
    ESP_LOGI(TAG, "Random delay: %lu ms", random_delay);
    return random_delay;
}

/**
 * @brief Task สำหรับกระพริบ LED แบบสุ่ม
 * LED แต่ละดวงจะมีสถานะสุ่ม และเวลาหน่วงก็สุ่มด้วย
 */
void random_blink_task(void *pvParameters) {
    int pattern_count = 0;
    
    ESP_LOGI(TAG, "Random LED Blinking Started!");
    ESP_LOGI(TAG, "Delay range: %d - %d ms", MIN_DELAY, MAX_DELAY);
    
    while (1) {
        pattern_count++;
        ESP_LOGI(TAG, "--- Pattern #%d ---", pattern_count);
        
        // สุ่มสถานะ LED ทั้ง 3 ดวง
        random_led_control();
        
        // สุ่มเวลาหน่วง
        uint32_t delay_time = get_random_delay();
        
        // หน่วงเวลาตามที่สุ่มได้
        vTaskDelay(pdMS_TO_TICKS(delay_time));
    }
}

/**
 * @brief Main application entry point
 */
void app_main(void) {
    ESP_LOGI(TAG, "ESP32 Random LED Blinking Demo Started");
    ESP_LOGI(TAG, "LEDs: GPIO2, GPIO4, GPIO5");
    ESP_LOGI(TAG, "Random delay range: %d-%d ms", MIN_DELAY, MAX_DELAY);
    
    // Initialize LEDs
    led_init();
    
    // ตั้งค่าเริ่มต้น - ปิด LED ทุกดวง
    for (int i = 0; i < NUM_LEDS; i++) {
        gpio_set_level(led_pins[i], 0);
    }
    
    // Create Random Blink task
    xTaskCreate(
        random_blink_task,       // Function pointer
        "random_blink_task",     // Task name
        2048,                    // Stack size (bytes)
        NULL,                    // Parameters
        5,                       // Priority
        NULL                     // Task handle
    );
    
    ESP_LOGI(TAG, "Random LED blinking task created - Let the chaos begin! 🎲");
}