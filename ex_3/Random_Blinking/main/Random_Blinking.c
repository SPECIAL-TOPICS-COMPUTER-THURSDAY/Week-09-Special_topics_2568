#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/ledc.h"
#include "esp_log.h"
#include "esp_random.h"

// กำหนด GPIO และ PWM Channels สำหรับ Random Blinking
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
#define FADE_TIME_MIN   1000               // 1 วินาที minimum
#define FADE_TIME_MAX   4000               // 4 วินาที maximum

// Arrays สำหรับ GPIO pins และ channels
static const gpio_num_t led_gpios[NUM_LEDS] = {LED1_GPIO, LED2_GPIO, LED3_GPIO};
static const ledc_channel_t led_channels[NUM_LEDS] = {LEDC_CHANNEL_0, LEDC_CHANNEL_1, LEDC_CHANNEL_2};
static const char *led_names[NUM_LEDS] = {"LED1", "LED2", "LED3"};

static const char *TAG = "RANDOM_BREATHING_PWM";

void ledc_init(void) {
    ESP_LOGI(TAG, "Initializing PWM for Random Breathing (3 LEDs)");
    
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
 * @brief สุ่มเวลา fade ระหว่าง min ถึง max
 */
uint32_t get_random_fade_time(void) {
    uint32_t random_time = (esp_random() % (FADE_TIME_MAX - FADE_TIME_MIN + 1)) + FADE_TIME_MIN;
    return random_time;
}

/**
 * @brief สุ่ม duty cycle (ความเข้มแสง) ระหว่าง 0-8191
 */
uint32_t get_random_brightness(void) {
    // สุ่มระหว่าง 0-8191, แต่มีโอกาสได้ 0 หรือ เต็ม brightness มากกว่า
    uint32_t random_choice = esp_random() % 10;
    
    if (random_choice < 3) {
        return 0;        // 30% โอกาสได้ปิด
    } else if (random_choice < 6) {
        return 8191;     // 30% โอกาสได้เต็ม brightness
    } else {
        return esp_random() % 8192;  // 40% โอกาสได้ brightness สุ่ม
    }
}

/**
 * @brief สร้าง random breathing effect สำหรับ LED ทั้ง 3 ดวง
 */
void random_breathing_pattern(void) {
    static int pattern_count = 0;
    pattern_count++;
    
    ESP_LOGI(TAG, "=== Random Pattern #%d ===", pattern_count);
    
    // สุ่ม target brightness และ fade time สำหรับแต่ละ LED
    for (int i = 0; i < NUM_LEDS; i++) {
        uint32_t target_brightness = get_random_brightness();
        uint32_t fade_time = get_random_fade_time();
        
        ESP_LOGI(TAG, "%s: Breathing to %lu%% in %lu ms", 
                led_names[i], 
                (target_brightness * 100) / 8191, 
                fade_time);
        
        // เริ่ม fade ไปยัง target brightness
        ESP_ERROR_CHECK(ledc_set_fade_with_time(LEDC_MODE, 
            led_channels[i], target_brightness, fade_time));
        ESP_ERROR_CHECK(ledc_fade_start(LEDC_MODE, 
            led_channels[i], LEDC_FADE_NO_WAIT)); // ไม่รอ เพื่อให้ fade พร้อมกัน
    }
    
    // หาเวลา fade ที่นานที่สุด เพื่อรอให้เสร็จทุกตัว
    uint32_t max_fade_time = FADE_TIME_MAX;
    
    // รอให้ fade เสร็จสิ้น
    ESP_LOGI(TAG, "Waiting for breathing transitions to complete...");
    vTaskDelay(pdMS_TO_TICKS(max_fade_time + 500)); // +500ms buffer
    
    // สุ่มเวลา hold pattern
    uint32_t hold_time = (esp_random() % 3000) + 500; // 0.5-3.5 วินาที
    ESP_LOGI(TAG, "Holding pattern for %lu ms", hold_time);
    vTaskDelay(pdMS_TO_TICKS(hold_time));
}

void app_main(void) {
    ESP_LOGI(TAG, "Starting Random PWM Breathing Effect");
    ESP_LOGI(TAG, "3 LEDs will randomly breathe with different patterns");
    ESP_LOGI(TAG, "Brightness range: 0-100%%, Fade time: %d-%d ms", FADE_TIME_MIN, FADE_TIME_MAX);
    
    // Initialize PWM
    ledc_init();
    
    // เริ่มต้นด้วยการปิด LED ทุกดวง
    for (int i = 0; i < NUM_LEDS; i++) {
        ESP_ERROR_CHECK(ledc_set_duty(LEDC_MODE, led_channels[i], 0));
        ESP_ERROR_CHECK(ledc_update_duty(LEDC_MODE, led_channels[i]));
    }
    
    ESP_LOGI(TAG, "Random breathing patterns started!");
    ESP_LOGI(TAG, "Each LED will breathe independently with random:");
    ESP_LOGI(TAG, "- Target brightness (0%%, 100%%, or random)");
    ESP_LOGI(TAG, "- Fade timing (1-4 seconds)");
    ESP_LOGI(TAG, "- Hold duration (0.5-3.5 seconds)");
    
    while (1) {
        // สร้าง random breathing pattern
        random_breathing_pattern();
    }
}