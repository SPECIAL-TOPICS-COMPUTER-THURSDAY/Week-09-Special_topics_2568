#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/ledc.h"
#include "esp_log.h"

// กำหนด GPIO และ PWM Channels สำหรับ LED 3 ดวง
#define LED1_GPIO       GPIO_NUM_2
#define LED2_GPIO       GPIO_NUM_4
#define LED3_GPIO       GPIO_NUM_5
#define NUM_LEDS        3

#define LEDC_TIMER      LEDC_TIMER_0
#define LEDC_MODE       LEDC_LOW_SPEED_MODE
#define LEDC_CHANNEL_0  LEDC_CHANNEL_0
#define LEDC_CHANNEL_1  LEDC_CHANNEL_1
#define LEDC_CHANNEL_2  LEDC_CHANNEL_2
#define LEDC_DUTY_RES   LEDC_TIMER_13_BIT  // 8192 levels
#define LEDC_FREQUENCY  5000               // 5kHz
#define FADE_TIME       1500               // 1.5 วินาที (เร็วขึ้นสำหรับ Knight Rider)

// Arrays สำหรับ GPIO pins และ channels
static const gpio_num_t led_gpios[NUM_LEDS] = {LED1_GPIO, LED2_GPIO, LED3_GPIO};
static const ledc_channel_t led_channels[NUM_LEDS] = {LEDC_CHANNEL_0, LEDC_CHANNEL_1, LEDC_CHANNEL_2};
static const char *led_names[NUM_LEDS] = {"LED1", "LED2", "LED3"};

static const char *TAG = "KNIGHT_RIDER_PWM";

void ledc_init(void) {
    ESP_LOGI(TAG, "Initializing PWM for 3 LEDs");
    
    // Configure timer (ใช้ timer เดียวสำหรับทุก channel)
    ledc_timer_config_t ledc_timer = {
        .duty_resolution = LEDC_DUTY_RES,
        .freq_hz = LEDC_FREQUENCY,
        .speed_mode = LEDC_MODE,
        .timer_num = LEDC_TIMER,
        .clk_cfg = LEDC_AUTO_CLK,
    };
    ESP_ERROR_CHECK(ledc_timer_config(&ledc_timer));
    
    // Configure channels สำหรับ LED ทั้ง 3 ดวง
    for (int i = 0; i < NUM_LEDS; i++) {
        ledc_channel_config_t ledc_channel = {
            .channel    = led_channels[i],
            .duty       = 0,
            .gpio_num   = led_gpios[i],
            .speed_mode = LEDC_MODE,
            .hpoint     = 0,
            .timer_sel  = LEDC_TIMER,
        };
        ESP_ERROR_CHECK(ledc_channel_config(&ledc_channel));
        ESP_LOGI(TAG, "%s (GPIO %d) configured on channel %d", 
                led_names[i], led_gpios[i], led_channels[i]);
    }
    
    // Initialize fade service
    ESP_ERROR_CHECK(ledc_fade_func_install(0));
    ESP_LOGI(TAG, "PWM initialization completed");
}

/**
 * @brief ปิด LED ทุกดวง
 */
void turn_off_all_leds(void) {
    for (int i = 0; i < NUM_LEDS; i++) {
        ESP_ERROR_CHECK(ledc_set_duty(LEDC_MODE, led_channels[i], 0));
        ESP_ERROR_CHECK(ledc_update_duty(LEDC_MODE, led_channels[i]));
    }
}

/**
 * @brief สร้าง breathing effect สำหรับ LED ดวงที่ระบุ
 * @param led_index: index ของ LED (0-2)
 */
void led_breathing_effect(int led_index) {
    if (led_index < 0 || led_index >= NUM_LEDS) {
        ESP_LOGW(TAG, "Invalid LED index: %d", led_index);
        return;
    }
    
    ESP_LOGI(TAG, "%s breathing effect started", led_names[led_index]);
    
    // หายใจเข้า (Fade IN: 0% → 100%)
    ESP_LOGI(TAG, "%s breathing IN...", led_names[led_index]);
    ESP_ERROR_CHECK(ledc_set_fade_with_time(LEDC_MODE, 
        led_channels[led_index], 8191, FADE_TIME));
    ESP_ERROR_CHECK(ledc_fade_start(LEDC_MODE, 
        led_channels[led_index], LEDC_FADE_WAIT_DONE));
    
    // หายใจออก (Fade OUT: 100% → 0%)
    ESP_LOGI(TAG, "%s breathing OUT...", led_names[led_index]);
    ESP_ERROR_CHECK(ledc_set_fade_with_time(LEDC_MODE, 
        led_channels[led_index], 0, FADE_TIME));
    ESP_ERROR_CHECK(ledc_fade_start(LEDC_MODE, 
        led_channels[led_index], LEDC_FADE_WAIT_DONE));
}

void app_main(void) {
    ESP_LOGI(TAG, "Starting Knight Rider PWM Breathing Effect");
    ESP_LOGI(TAG, "3 LEDs will move back and forth with breathing effect");
    
    // Initialize PWM
    ledc_init();
    
    // ตั้งค่าเริ่มต้น - ปิด LED ทุกดวง
    turn_off_all_leds();
    
    int current_led = 0;        // LED ปัจจุบันที่เปิด (0-2)
    int direction = 1;          // ทิศทาง: 1 = ไปข้างหน้า, -1 = ย้อนกลับ
    
    while (1) {
        ESP_LOGI(TAG, "=== Knight Rider Cycle ===");
        
        // ทำ breathing effect สำหรับ LED ปัจจุบัน
        led_breathing_effect(current_led);
        
        // คำนวณ LED ดวงถัดไป
        current_led += direction;
        
        // ตรวจสอบขอบเขตและเปลี่ยนทิศทาง
        if (current_led >= NUM_LEDS - 1) {
            current_led = NUM_LEDS - 1;
            direction = -1;  // เปลี่ยนเป็นย้อนกลับ
            ESP_LOGI(TAG, "Direction changed: BACKWARD");
        } else if (current_led <= 0) {
            current_led = 0;
            direction = 1;   // เปลี่ยนเป็นไปข้างหน้า
            ESP_LOGI(TAG, "Direction changed: FORWARD");
        }
        
        ESP_LOGI(TAG, "Next LED: %s", led_names[current_led]);
    }
}