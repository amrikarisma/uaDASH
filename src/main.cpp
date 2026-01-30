
#include <Arduino.h>
#include "display_driver.h"
#include "updaters.h"
#include "mutex.h"

static lv_disp_draw_buf_t draw_buf;
static lv_color_t disp_draw_buf1[LCD_WIDTH * LCD_HEIGHT / 10];
static lv_color_t disp_draw_buf2[LCD_WIDTH * LCD_HEIGHT / 10];
static lv_disp_drv_t disp_drv;

void setup(void) {

#ifdef DEBUG
  Serial.begin(115200);
  delay(2000); // Wait longer for USB serial
  Serial.println("");
  Serial.println("==================================================");
  Serial.println("uaDASH Starting up...");
  Serial.println("Build: " __DATE__ " " __TIME__);
  Serial.println("ESP32-S3 Free Heap: " + String(ESP.getFreeHeap()) + " bytes");
  Serial.println("Setup starting");
  Serial.flush();
#endif

  mutex_init();
#ifdef DEBUG
  Serial.println("Mutex initialized");
  Serial.flush();
#endif
  
  lcd_panel_start();
#ifdef DEBUG
  Serial.println("LCD panel started");
  Serial.flush();
#endif
  
  lv_init();
#ifdef DEBUG
  Serial.println("LVGL initialized");
  Serial.flush();
#endif

  // disp_draw_buf1 = (lv_color_t *)heap_caps_malloc(sizeof(lv_color_t) * LCD_WIDTH * LCD_HEIGHT / 10, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  // disp_draw_buf2 = (lv_color_t *)heap_caps_malloc(sizeof(lv_color_t) * LCD_WIDTH * LCD_HEIGHT / 10, MALLOC_CAP_INTERNAL | MALLOC_CAP_8BIT);
  lv_disp_draw_buf_init(&draw_buf, disp_draw_buf1, disp_draw_buf2, LCD_WIDTH * LCD_HEIGHT / 10);

  lv_disp_drv_init(&disp_drv);
  disp_drv.hor_res = LCD_WIDTH;
  disp_drv.ver_res = LCD_HEIGHT;
  disp_drv.flush_cb = disp_flush_callback;
  disp_drv.draw_buf = &draw_buf;
  lv_disp_drv_register(&disp_drv);

  static lv_indev_drv_t indev_drv;
  lv_indev_drv_init(&indev_drv);
  indev_drv.type = LV_INDEV_TYPE_POINTER;
  indev_drv.read_cb = &touchpad_read;
  lv_indev_drv_register(&indev_drv);
#ifdef ECU_SPEEDUINO
  // Initialize Speeduino ECU communication
  speeduinoECU.begin(115200);
#ifdef DEBUG
  Serial.println("Speeduino ECU initialized");
#endif
#endif
  // Crate task get data and updater
#ifdef ECU_SPEEDUINO
  xTaskCreatePinnedToCore(TaskSpeeduinoReceiver, "TaskSpeeduinoReceiver", 4 * 1024, NULL, 1, NULL, 0);
#elif defined(ECU_RUSEFI)
  xTaskCreatePinnedToCore(TaskRusEFICANReceiver, "TaskRusEFICANReceiver", 4 * 1024, NULL, 1, NULL, 0);
#elif defined(ECU_HALTECH)
  xTaskCreatePinnedToCore(TaskHaltechCANReceiver, "TaskHaltechCANReceiver", 4 * 1024, NULL, 1, NULL, 0);
#else
  // Fallback to original TaskCANReceiver if no specific ECU is defined
  xTaskCreatePinnedToCore(TaskCANReceiver, "TaskCANReceiver", 4 * 1024, NULL, 1, NULL, 0);
#endif
  xTaskCreatePinnedToCore(TaskHeartbeat, "TaskHeartbeat", 2 * 1024, NULL, 1, NULL, 0);

  ui_init();

#ifdef DEBUG
  Serial.println("UI initialized");
  Serial.println("Setup done");
  Serial.flush();
#endif
}

void loop(void) {
#ifdef DEBUG
  static unsigned long lastPrint = 0;
  if (millis() - lastPrint > 5000) {
    Serial.println("Loop running...");
    Serial.flush();
    lastPrint = millis();
  }
#endif
  
  if (xSemaphoreTake(uiMutex, portMAX_DELAY) == pdTRUE) {
    lv_timer_handler();
    xSemaphoreGive(uiMutex);
  }

  vTaskDelay(pdMS_TO_TICKS(5));
}