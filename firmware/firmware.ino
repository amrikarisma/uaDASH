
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
  delay(1000); // Give serial time to initialize
  Serial.println();
  Serial.println("================================");
  Serial.println("ESP32-S3 uaDASH Starting...");
  Serial.printf("Free heap: %d bytes\n", ESP.getFreeHeap());
  Serial.println("================================");
#endif

  mutex_init();
  lcd_panel_start();
  lv_init();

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

  // Load warning settings first to determine ECU configuration
  getWarningsSet();
  
  // Initialize ECU communication based on runtime settings
  if (warningSet.ecuProtocol == 0) {
    // Serial Speeduino mode
#ifdef ECU_SPEEDUINO
    //speeduinoECU.begin(115200); // Temporarily commented out
#ifdef DEBUG
    Serial.println("Speeduino ECU initialized (Serial mode)");
#endif
    xTaskCreatePinnedToCore(TaskSpeeduinoReceiver, "TaskSpeeduinoReceiver", 4 * 1024, NULL, 1, NULL, 0);
#endif
  } else {
    // CAN Bus mode - choose protocol based on setting
    if (warningSet.ecuProtocol == 1) {
      // Haltech 1Mbit
#ifdef DEBUG
      Serial.println("Starting Haltech CAN Task (1Mbit)");
#endif
      xTaskCreatePinnedToCore(TaskHaltechCANReceiver, "TaskHaltechCANReceiver", 4 * 1024, NULL, 1, NULL, 0);
    } else if (warningSet.ecuProtocol == 2) {
      // RusEFI 500Mbit  
#ifdef DEBUG
      Serial.println("Starting RusEFI CAN Task (500Mbit)");
#endif
      xTaskCreatePinnedToCore(TaskRusEFICANReceiver, "TaskRusEFICANReceiver", 4 * 1024, NULL, 1, NULL, 0);
    } else {
      // Default fallback to Haltech
#ifdef DEBUG
      Serial.println("Starting Haltech CAN Task (default)");
#endif
      xTaskCreatePinnedToCore(TaskHaltechCANReceiver, "TaskHaltechCANReceiver", 4 * 1024, NULL, 1, NULL, 0);
    }
    
    // Note: TaskHeartbeat now managed by individual CAN tasks
    // RusEFI creates heartbeat task, Haltech doesn't need it
#ifdef DEBUG
    Serial.println("CAN tasks started - Heartbeat will be managed per protocol");
#endif
  }

  ui_init();
  
  // Initialize protocol status display after UI is ready
  initializeProtocolStatus();

#ifdef DEBUG
  Serial.println("================================");
  Serial.println("✅ Setup completed successfully!");
  Serial.printf("Free heap after init: %d bytes\n", ESP.getFreeHeap());
  Serial.printf("Protocol Status - Active: %d (%s), Running: %s\n", 
                getCurrentProtocol(), getProtocolName(getCurrentProtocol()), 
                isProtocolActive() ? "YES" : "NO");
  Serial.println("Ready for operation...");
  Serial.println("================================");
#endif
}

void loop(void) {
  // Check for heap corruption that could cause boot loops
  static unsigned long lastHeapCheck = 0;
  if (millis() - lastHeapCheck > 10000) { // Check every 10 seconds
    if (ESP.getFreeHeap() < 10000) {
#ifdef DEBUG
      Serial.printf("⚠️  Low heap warning: %d bytes\n", ESP.getFreeHeap());
#endif
    }
    lastHeapCheck = millis();
  }
  
  if (xSemaphoreTake(uiMutex, portMAX_DELAY) == pdTRUE) {
    lv_timer_handler();
    xSemaphoreGive(uiMutex);
  }

  vTaskDelay(pdMS_TO_TICKS(5));
}