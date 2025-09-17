#include "freertos/FreeRTOS.h"
#include "freertos/task.h"
#include "driver/ledc.h"
#include "esp_log.h"

// กำหนด GPIO และ PWM Channels สำหรับ Binary Counter
#define LED1_GPIO       GPIO_NUM_2      // MSB (Bit 2) - ซ้ายสุด
#define LED2_GPIO       GPIO_NUM_4      // Middle (Bit 1) - กลาง  
#define LED3_GPIO       GPIO_NUM_5      // LSB (Bit 0) - ขวาสุด
#define NUM_LEDS        3

#define LEDC_TIMER      LEDC_TIMER_0
#define LEDC_MODE       LEDC_LOW_SPEED_MODE
#define LEDC_CHANNEL_0  LEDC_CHANNEL_0
#define LEDC_CHANNEL_1  LEDC_CHANNEL_1
#define LEDC_CHANNEL_2  LEDC_CHANNEL_2
#define LEDC_DUTY_RES   LEDC_TIMER_13_BIT  // 8192 levels
#define LEDC_FREQUENCY  5000               // 5kHz
#define FADE_TIME       1500               // 1.5 วินาที per fade
#define HOLD_TIME       1000               // 1 วินาที hold time ระหว่างแต่ละเลข

// Arrays สำหรับ GPIO pins และ channels (แก้ปัญหา bit swap)
static const gpio_num_t led_gpios[NUM_LEDS] = {LED1_GPIO, LED2_GPIO, LED3_GPIO};
static const ledc_channel_t led_channels[NUM_LEDS] = {LEDC_CHANNEL_0, LEDC_CHANNEL_1, LEDC_CHANNEL_2};
static const char *led_names[NUM_LEDS] = {"LED1(MSB)", "LED2(Mid)", "LED3(LSB)"};

static const char *TAG = "BINARY_COUNTER_PWM";

void ledc_init(void) {
    ESP_LOGI(TAG, "Initializing PWM for Binary Counter (3 LEDs)");
    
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
 * @brief แสดงเลขฐาน 2 บน LED ทั้ง 3 ดวงด้วย PWM breathing effect
 * @param number: เลขที่ต้องการแสดง (0-7)
 *                LED1 = Bit 2 (MSB) - ซ้ายสุด
 *                LED2 = Bit 1 (Middle) - กลาง
 *                LED3 = Bit 0 (LSB) - ขวาสุด
 */
void binary_display_pwm(int number) {
    // ตรวจสอบว่าเลขอยู่ในช่วง 0-7
    if (number < 0 || number > 7) {
        ESP_LOGW(TAG, "Invalid number: %d. Should be 0-7", number);
        return;
    }
    
    // แยก bit แต่ละตำแหน่ง (แก้ปัญหา bit swap)
    int bit0 = number & 0x01;         // Bit 0 (LSB) - LED3 (ขวาสุด)
    int bit1 = (number >> 1) & 0x01; // Bit 1 - LED2 (กลาง)  
    int bit2 = (number >> 2) & 0x01; // Bit 2 (MSB) - LED1 (ซ้ายสุด)
    
    int bits[NUM_LEDS] = {bit2, bit1, bit0}; // [LED1, LED2, LED3]
    
    ESP_LOGI(TAG, "Displaying Binary: %d%d%d (Decimal: %d) [LED1 LED2 LED3]", 
             bit2, bit1, bit0, number);
    
    // ตั้งค่า PWM สำหรับแต่ละ LED พร้อมกัน
    for (int i = 0; i < NUM_LEDS; i++) {
        uint32_t target_duty = bits[i] ? 8191 : 0; // เต็ม brightness หรือ ปิด
        
        // เริ่ม fade ไปยัง target duty
        ESP_ERROR_CHECK(ledc_set_fade_with_time(LEDC_MODE, 
            led_channels[i], target_duty, FADE_TIME));
        ESP_ERROR_CHECK(ledc_fade_start(LEDC_MODE, 
            led_channels[i], LEDC_FADE_NO_WAIT)); // ไม่รอให้เสร็จ เพื่อให้ fade พร้อมกัน
        
        ESP_LOGI(TAG, "%s: %s", led_names[i], bits[i] ? "BREATHING ON" : "BREATHING OFF");
    }
    
    // รอให้ fade เสร็จสิ้นทุก channel
    vTaskDelay(pdMS_TO_TICKS(FADE_TIME + 100)); // +100ms buffer
    
    // Hold สถานะปัจจุบันสักครู่
    ESP_LOGI(TAG, "Holding pattern for %d ms", HOLD_TIME);
    vTaskDelay(pdMS_TO_TICKS(HOLD_TIME));
}

void app_main(void) {
    ESP_LOGI(TAG, "Starting PWM Binary Counter with Breathing Effect");
    ESP_LOGI(TAG, "LED Mapping: LED1(GPIO2)=MSB, LED2(GPIO4)=Middle, LED3(GPIO5)=LSB");
    ESP_LOGI(TAG, "Display Order: LED1 LED2 LED3 (Left to Right)");
    ESP_LOGI(TAG, "Counting from 000 to 111 with breathing transitions");
    
    // Initialize PWM
    ledc_init();
    
    int counter = 0;  // เริ่มต้นที่ 0 (000 ในฐาน 2)
    
    ESP_LOGI(TAG, "Binary Counter Started - PWM Breathing Mode");
    
    while (1) {
        ESP_LOGI(TAG, "=== Counter: %d ===", counter);
        
        // แสดงเลขฐาน 2 ด้วย PWM breathing effect
        binary_display_pwm(counter);
        
        // เพิ่มตัวนับ และวนกลับเมื่อถึง 8
        counter++;
        if (counter > 7) {  // เมื่อเกิน 111 (7)
            counter = 0;    // กลับไป 000 (0)
            ESP_LOGI(TAG, "*** Counter reset to 000 - Starting new cycle ***");
            
            // พัก 2 วินาทีก่อนเริ่มรอบใหม่
            vTaskDelay(pdMS_TO_TICKS(2000));
        }
    }
}