#include "updaters.h"

ESP32S3_TWAI can;
bool uiUpdatesSuspended = false; // Global flag to suspend UI updates during transitions
Preferences preferences;

// Global state variables (defined here, declared extern in updaters.h)
struct_message myData;
struct_message old_myData;
warning_set warningSet;
engine_set engineConfig;
bool changeMapWidget;
bool canEngineConfig;
bool checkEngineConfig;

// Global protocol status
static int currentActiveProtocol = -1;
static bool protocolTaskRunning = false;

// Protocol switching state for deferred switching during screen transitions
static bool protocolChangeRequested = false;
static int requestedProtocol = -1;

#ifdef ECU_SPEEDUINO
// Stub ECUData structure
struct ECUData {
    uint16_t rpm = 0;
    uint8_t tps = 0;
    uint8_t coolantTemp = 0;
    uint8_t intakeTemp = 0;
    uint16_t map = 0;
    uint8_t batteryVoltage = 0;
    uint8_t afr = 0;
    uint8_t ignitionAngle = 0;
    uint16_t injectorDuty = 0;
    uint8_t speed = 0;
    uint16_t fuelLevel = 0;
    uint8_t fuelPressure = 0;
    uint8_t oilPressure = 0;
    uint16_t baroPressure = 0;
    bool engineRunning = false;
    bool dataValid = false;
    unsigned long lastUpdate = 0;
    bool engineSync = false;
    bool acOn = false;
    bool aseActive = false;
    bool wueActive = false;
    bool revLimit = false;
    bool launchActive = false;
    bool fanOn = false;
    bool dfcoActive = false;
};

// Stub implementation for SpeeduinoComm to fix linking issues
class SpeeduinoComm {
private:
  bool initialized = false;
public:
  SpeeduinoComm() {}
  void begin(unsigned long baud) { initialized = true; }
  void update() {}
  bool isDataAvailable() { return false; }
  ECUData getData() { 
    ECUData dummy;
    memset(&dummy, 0, sizeof(dummy));
    return dummy;
  }
};

SpeeduinoComm speeduinoECU;

void TaskSpeeduinoReceiver(void *pvParameters) {
    currentActiveProtocol = 0;
    protocolTaskRunning = true;
    
    // Settings already loaded - don't reload to avoid overwriting protocol changes
    changeMapWidget = true;
    canEngineConfig = false;
    checkEngineConfig = false; // Speeduino doesn't use CAN engine config

    // Initialize Speeduino ECU communication
    speeduinoECU.begin(115200);

    // Start UI update tickers
    static Ticker updateUiFast;
    static Ticker updateUiMid; 
    static Ticker updateUiSlow;
    
    updateUiFast.attach_ms(PERIOD_FAST_MS, fastUpdate);
    updateUiMid.attach_ms(PERIOD_MID_MS, midUpdate);
    updateUiSlow.attach_ms(PERIOD_SLOW_MS, slowUpdate);

    unsigned long lastDebugTime = 0;
    
    while (1) {
        // Check if protocol has changed
        if (warningSet.ecuProtocol != 0) {
            protocolTaskRunning = false;
            vTaskDelete(NULL); // End this task
        }
        
        // Update Speeduino communication every 5 seconds
        if (millis() - lastDebugTime > 5000) {
            lastDebugTime = millis();
        }
        
        // Update Speeduino communication
        speeduinoECU.update();
        
        // Get ECU data and update myData structure
        if (speeduinoECU.isDataAvailable()) {
            ECUData ecuData = speeduinoECU.getData();
            
            if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
                myData.rpm = ecuData.rpm;
                myData.speed = ecuData.speed;
                myData.clt = ecuData.coolantTemp;
                myData.iat = ecuData.intakeTemp;
                myData.map = ecuData.map;
                myData.Vbat = ecuData.batteryVoltage / 10.0;
                myData.afr = ecuData.afr / 10.0;
                myData.oilPress = ecuData.oilPressure;
                myData.oilTemp = 85; // Placeholder - Speeduino doesn't have oil temp
                myData.fuelPress = ecuData.fuelPressure;
                myData.fuelLevel = ecuData.fuelLevel;
                xSemaphoreGive(dataMutex);
            }
        }
        
        vTaskDelay(pdMS_TO_TICKS(20)); // 50Hz update rate
    }
}
#endif

void TaskHeartbeat(void *pvParameters)
{
  // Only run heartbeat for RusEFI protocol (protocol 2)
  // Haltech doesn't need heartbeat - it's receive-only  
  if (warningSet.ecuProtocol != 2) {
    vTaskDelete(NULL);
    return;
  }
  
  // Wait longer for CAN bus to be properly initialized by RusEFI task
  vTaskDelay(pdMS_TO_TICKS(5000));
  
  uint8_t data[] = {(uint8_t)bench_test_magic_numbers_e::BENCH_HEADER, 0x00, 0x55, 0xAA, 0x00};
  uint8_t countHeartbeat = 0;
  uint32_t error_count = 0;
  uint32_t success_count = 0;
  unsigned long lastStatusReport = 0;
  
  while (1)
  {
    // Double-check protocol hasn't changed
    if (warningSet.ecuProtocol != 2) {
      vTaskDelete(NULL);
    }
    
    data[4] = countHeartbeat;
    
    // Send heartbeat message to RusEFI ECU
    if (can.send((uint32_t)bench_test_packet_ids_e::DASH_ALIVE, data, sizeof(data), true))
    {
      success_count++;
      // Reset error count on successful transmission
      if (error_count > 0 && success_count % 10 == 0) {
        error_count = 0; // Reset error count after successful recovery
      }
    }
    else
    {
      error_count++;
      
      // Report errors less frequently to avoid spam
      if (millis() - lastStatusReport > 5000) { // Every 5 seconds
        lastStatusReport = millis();
      }
    }
    
    countHeartbeat++;
    vTaskDelay(pdMS_TO_TICKS(PERIOD_HEARTBEAT_MS));
  }
}

void TaskCANReceiver(void *pvParameters)
{
  currentActiveProtocol = 2; // RusEFI
  protocolTaskRunning = true;
  
  uint32_t id;
  uint8_t data[8];
  uint8_t length;
  bool extended;

  Ticker updateUiFast;
  Ticker updateUiMid;
  Ticker updateUiSlow;

  // Settings already loaded - don't reload to avoid overwriting protocol changes
  changeMapWidget = true;
  canEngineConfig = false;
  checkEngineConfig = true;

  bool ret = false;

  // Initialize CAN with RusEFI speed (500kbps)
  while (!ret)
  {
    ret = can.init(CAN_TX_PIN, CAN_RX_PIN, CAN_BAUDRATE_500K);
    if (!ret) {
      vTaskDelay(pdMS_TO_TICKS(1000)); // Wait before retry
    }
  }

  ret = can.alertConfigure();
  
  // Start heartbeat task for RusEFI
  static TaskHandle_t heartbeatTask = NULL;
  if (heartbeatTask == NULL) {
    xTaskCreate(TaskHeartbeat, "HeartbeatTask", 2048, NULL, 1, &heartbeatTask);
  }

  updateUiFast.attach_ms(PERIOD_FAST_MS, fastUpdate);
  updateUiMid.attach_ms(PERIOD_MID_MS, midUpdate);
  updateUiSlow.attach_ms(PERIOD_SLOW_MS, slowUpdate);

  unsigned long lastDebugTime = 0;

  while (1)
  {
    // Check if protocol has changed
    if (warningSet.ecuProtocol != 2) {
      protocolTaskRunning = false;
      vTaskDelete(NULL); // End this task
    }
    
    // Update every 5 seconds
    if (millis() - lastDebugTime > 5000) {
      lastDebugTime = millis();
    }
    
    // Check if message is received
    if (can.getAlerts())
    {
      // One or more messages received. Handle all.
      while (can.receive(&id, data, &length, &extended))
      {
        if (extended && checkEngineConfig)
        {
          if (id == (uint32_t)bench_test_packet_ids_e::ECU_CONFIG_BROADCAST)
          {
            if (data[0] == (uint8_t)bench_test_magic_numbers_e::BENCH_HEADER)
            {
              canEngineConfig = true;
              checkEngineConfig = false;
              engineConfig.displacement = data[2];
              engineConfig.trigger = data[3];
              engineConfig.camshape = data[4];
            }
          }
        }
        
        if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE)
        {
          switch (id)
          {
          case 0x201:
            myData.rpm = (data[1] << 8 | data[0]);
            myData.speed = data[6];
            break;
          case 0x203:
            myData.map = (data[1] << 8 | data[0]) * 0.0333;
            myData.clt = data[2] - 40;
            myData.iat = data[3] - 40;
            myData.fuelLevel = data[7] / 2;
            break;
          case 0x204:
            myData.oilPress = (data[3] << 8 | data[2]) * 0.0333;
            myData.oilTemp = data[4] - 40;
            myData.Vbat = (data[7] << 8 | data[6]) * 0.001;
            break;
          case 0x207:
            myData.afr = (data[1] << 8 | data[0]) * 0.00147;
            myData.fuelPress = (data[5] << 8 | data[4]) * 0.0333;
            break;
          }
          xSemaphoreGive(dataMutex);
        }
      }
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

// Haltech CAN Task (Protocol 1)
void TaskHaltechCANReceiver(void *pvParameters)
{
  currentActiveProtocol = 1; // Haltech
  protocolTaskRunning = true;
  
  uint32_t id;
  uint8_t data[8];
  uint8_t length;
  bool extended;

  Ticker updateUiFast;
  Ticker updateUiMid;
  Ticker updateUiSlow;

  // Settings already loaded - don't reload to avoid overwriting protocol changes
  changeMapWidget = true;
  canEngineConfig = false;
  checkEngineConfig = false; // Haltech uses different config method

  bool ret = false;

  // Initialize CAN with Haltech speed (1Mbps)
  while (!ret)
  {
    ret = can.init(CAN_TX_PIN, CAN_RX_PIN, CAN_BAUDRATE_1M);
    if (!ret) {
      vTaskDelay(pdMS_TO_TICKS(1000)); // Wait before retry
    }
  }

  ret = can.alertConfigure();

  updateUiFast.attach_ms(PERIOD_FAST_MS, fastUpdate);
  updateUiMid.attach_ms(PERIOD_MID_MS, midUpdate);
  updateUiSlow.attach_ms(PERIOD_SLOW_MS, slowUpdate);

  unsigned long lastDebugTime = 0;

  while (1)
  {
    // Check if protocol has changed
    if (warningSet.ecuProtocol != 1) {
      protocolTaskRunning = false;
      vTaskDelete(NULL); // End this task
    }
    
    // Debug output every 5 seconds
    if (millis() - lastDebugTime > 5000) {
      lastDebugTime = millis();
    }
    
    // Check if message is received
    if (can.getAlerts())
    {
      // One or more messages received. Handle all.
      while (can.receive(&id, data, &length, &extended))
      {
        if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE)
        {
          // Process Haltech data based on ID (corrected implementation)
          switch (id)
          {
          case 0x360: {
            myData.rpm = (data[0] << 8) | data[1];
            uint16_t map = (data[2] << 8) | data[3];
            uint16_t tps_raw = (data[4] << 8) | data[5];
            myData.map = map / 10.0;
            myData.tps = tps_raw / 10.0;
            break;
          }
          case 0x361: {
            uint16_t fuel_pressure = (data[0] << 8) | data[1];
            myData.fuelPress = fuel_pressure / 10.0 - 101.3;
            uint16_t oil_pressure = (data[2] << 8) | data[3];
            myData.oilPress = oil_pressure / 10.0 - 101.3;
            break;
          }
          case 0x368: {
            uint16_t afr_raw = (data[0] << 8) | data[1];
            float lambda = afr_raw / 1000.0;
            myData.afr = lambda * 14.7;
            break;
          }
          case 0x369: {
            uint16_t trigger_raw = (data[0] << 8) | data[1];
            myData.triggerError = trigger_raw;
            break;
          }
          case 0x370: {
            // Vehicle Speed from CAN
            uint16_t vss_raw = (data[0] << 8) | data[1];
            myData.speed = vss_raw / 10.0;
            break;
          }
          case 0x372: {
            uint16_t voltage = (data[0] << 8) | data[1];
            myData.Vbat = voltage / 10.0;
            break;
          }
          case 0x3E0: {
            uint16_t clt_raw = (data[0] << 8) | data[1];
            uint16_t iat_raw = (data[2] << 8) | data[3];
            float clt_k = clt_raw / 10.0;
            float iat_k = iat_raw / 10.0;
            myData.clt = clt_k - 273.15;
            myData.iat = iat_k - 273.15;
            break;
          }
          case 0x3E2: {
            uint16_t fuel_level_raw = (data[0] << 8) | data[1];
            myData.fuelLevel = fuel_level_raw / 10.0; // y = x/10
            break;
          }
          case 0x3E4: {
            myData.dfco = (data[1] << 8) | data[4];
            myData.launch = (data[2] << 8) | data[6];
            myData.airCon = (data[3] << 8) | data[4];
            myData.fan = (data[3] << 8) | data[0];
            myData.rev = (data[2] << 8) | data[5];
            break;
          }
          case 0x362: {
            uint16_t adv_raw = (data[4] << 8) | data[5];
            myData.adv = adv_raw / 10.0;
            break;
          }
          default:
            break;
          }
          xSemaphoreGive(dataMutex);
        }
      }
    }
    vTaskDelay(pdMS_TO_TICKS(5));
  }
}

// Protocol Management Functions
static TaskHandle_t currentECUTask = NULL;

void startECUTask() {
  // Stop any existing ECU task
  if (currentECUTask != NULL) {
    vTaskDelete(currentECUTask);
    currentECUTask = NULL;
    protocolTaskRunning = false;
  }
  
  // Start appropriate task based on settings
  if (warningSet.ecuProtocol == 0) {
    // Speeduino Serial Protocol
    xTaskCreate(TaskSpeeduinoReceiver, "SpeeduinoTask", 4096, NULL, 1, &currentECUTask);
  } else if (warningSet.ecuProtocol == 1) {
    // Haltech CAN Protocol
    xTaskCreate(TaskHaltechCANReceiver, "HaltechCANTask", 4096, NULL, 1, &currentECUTask);
  } else if (warningSet.ecuProtocol == 2) {
    // RusEFI CAN Protocol
    xTaskCreate(TaskCANReceiver, "RusEFICANTask", 4096, NULL, 1, &currentECUTask);
  }
}

void checkAndSwitchProtocol() {
  static int lastProtocol = -1;
  
  // Skip protocol switching if UI updates are suspended (during screen transitions)
  if (uiUpdatesSuspended) {
    // Mark protocol change as requested for later
    if (warningSet.ecuProtocol != lastProtocol) {
      protocolChangeRequested = true;
      requestedProtocol = warningSet.ecuProtocol;
    }
    return;
  }
  
  // Check if protocol has changed
  if (warningSet.ecuProtocol != lastProtocol) {
    lastProtocol = warningSet.ecuProtocol;
    
    // Small delay to ensure preferences are fully committed to flash
    delay(100);
    
    // Restart ECU task with new protocol
    startECUTask();
  }
}
void fastUpdate()
{
  // Check if UI updates are suspended during screen transitions  
  if (uiUpdatesSuspended) {
    return;
  }
  
  if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE)
  {
    if (xSemaphoreTake(uiMutex, portMAX_DELAY) == pdTRUE)
    {
      // Check if main screen is active and all UI elements are valid
      if (ui_mainScreen == NULL || lv_scr_act() != ui_mainScreen) {
        xSemaphoreGive(uiMutex);
        xSemaphoreGive(dataMutex);
        return;
      }
      
      // RPM - with comprehensive null checks
      if (ui_rpmVal0 && ui_rpmBar0 && lv_obj_is_valid(ui_rpmVal0) && lv_obj_is_valid(ui_rpmBar0) && myData.rpm != old_myData.rpm)
      {
        if (myData.rpm == 0)
        {
          lv_label_set_text(ui_rpmVal0, "0");
          lv_bar_set_value(ui_rpmBar0, 0, LV_ANIM_OFF);
        }
        else
        {
          int val = myData.rpm / 10;
          lv_bar_set_value(ui_rpmBar0, val, LV_ANIM_OFF);
          if (val > warningSet.rpm)
          {
            lv_obj_set_style_bg_color(ui_rpmBar0, lv_color_hex(0xFF0000), LV_PART_INDICATOR | LV_STATE_DEFAULT);
          }
          else
          {
            lv_obj_set_style_bg_color(ui_rpmBar0, lv_color_hex(0xE0FF00), LV_PART_INDICATOR | LV_STATE_DEFAULT);
          }
          lv_label_set_text_fmt(ui_rpmVal0, "%d0", val);
        }
        old_myData.rpm = myData.rpm;
      }
      // MAP - with comprehensive null checks
      if (ui_mapBar0 && ui_mapVal0 && lv_obj_is_valid(ui_mapBar0) && lv_obj_is_valid(ui_mapVal0) && myData.map != old_myData.map)
      {
        if (warningSet.isTurbo)
        {
          float d_map = (myData.map / 100) - 1.0;
          if (d_map >= 0)
          {
            lv_obj_set_style_bg_color(ui_mapBar0, lv_color_hex(0xE0FF00), LV_PART_INDICATOR | LV_STATE_DEFAULT);
          }
          else
          {
            lv_obj_set_style_bg_color(ui_mapBar0, lv_color_hex(0x01FF71), LV_PART_INDICATOR | LV_STATE_DEFAULT);
          }
          lv_label_set_text_fmt(ui_mapVal0, "%.2f", d_map);
        }
        else
        {
          lv_label_set_text_fmt(ui_mapVal0, "%.0f", myData.map);
        }
        lv_bar_set_value(ui_mapBar0, myData.map - 100, LV_ANIM_OFF);
        old_myData.map = myData.map;
      }
      // AFR - with comprehensive null checks
      if (ui_afrBar0 && ui_afrVal0 && lv_obj_is_valid(ui_afrBar0) && lv_obj_is_valid(ui_afrVal0) && myData.afr != old_myData.afr)
      {
        int l_bar = myData.afr * 10 - 150;
        lv_bar_set_value(ui_afrBar0, l_bar, LV_ANIM_OFF);
        lv_label_set_text_fmt(ui_afrVal0, "%0.1f", myData.afr);

        if ((l_bar > 10) || (l_bar < -25))
        {
          lv_obj_set_style_bg_color(ui_afrBar0, lv_color_hex(0xFF0000), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        }
        else if (l_bar > 0)
        {
          lv_obj_set_style_bg_color(ui_afrBar0, lv_color_hex(0x00FFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        }
        else
        {
          lv_obj_set_style_bg_color(ui_afrBar0, lv_color_hex(0xE0FF00), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        }
        old_myData.afr = myData.afr;
      }
      xSemaphoreGive(uiMutex);
    }
    xSemaphoreGive(dataMutex);
  }
}

void midUpdate()
{
  // Check if UI updates are suspended during screen transitions  
  if (uiUpdatesSuspended) {
    return;
  }
  
  if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE)
  {
    if (xSemaphoreTake(uiMutex, portMAX_DELAY) == pdTRUE)
    {
      // Check if main screen is active and all UI elements are valid
      if (ui_mainScreen == NULL || lv_scr_act() != ui_mainScreen) {
        xSemaphoreGive(uiMutex);
        xSemaphoreGive(dataMutex);
        return;
      }
      // VSS (Vehicle Speed Sensor) - with comprehensive null checks
      if (ui_speedVal0 && lv_obj_is_valid(ui_speedVal0) && myData.speed != old_myData.speed)
      {
        lv_label_set_text_fmt(ui_speedVal0, "%d", myData.speed);
        old_myData.speed = myData.speed;
      }
      // OIL Press - with comprehensive null checks
      if (ui_oilPressBar0 && ui_oilPressVal0 && lv_obj_is_valid(ui_oilPressBar0) && lv_obj_is_valid(ui_oilPressVal0) && myData.oilPress != old_myData.oilPress)
      {
        lv_bar_set_value(ui_oilPressBar0, myData.oilPress, LV_ANIM_ON);
        lv_label_set_text_fmt(ui_oilPressVal0, "%.1f", myData.oilPress / 100);
        if (myData.oilPress > warningSet.oilPress)
        {
          lv_obj_set_style_bg_color(ui_oilPressBar0, lv_color_hex(0xE6FF00), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        }
        else
        {
          lv_obj_set_style_bg_color(ui_oilPressBar0, lv_color_hex(0xFF0000), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        }
        old_myData.oilPress = myData.oilPress;
      }
      // Fuel Press - with comprehensive null checks
      if (ui_fuelPressBar0 && ui_fuelPressVal0 && lv_obj_is_valid(ui_fuelPressBar0) && lv_obj_is_valid(ui_fuelPressVal0) && myData.fuelPress != old_myData.fuelPress)
      {
        lv_bar_set_value(ui_fuelPressBar0, myData.fuelPress, LV_ANIM_ON); /// set low press
        lv_label_set_text_fmt(ui_fuelPressVal0, "%.1f", myData.fuelPress / 100);
        if (myData.fuelPress > warningSet.fuelPress)
        {
          lv_obj_set_style_bg_color(ui_fuelPressBar0, lv_color_hex(0xE6FF00), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        }
        else
        {
          lv_obj_set_style_bg_color(ui_fuelPressBar0, lv_color_hex(0xFF0000), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        }
        old_myData.fuelPress = myData.fuelPress;
      }
      xSemaphoreGive(uiMutex);
    }
    xSemaphoreGive(dataMutex);
  }
}

void slowUpdate()
{
  // Check if UI updates are suspended during screen transitions  
  if (uiUpdatesSuspended) {
    return;
  }
  
  // Check if main screen is active before updating UI elements
  if (ui_mainScreen == NULL || lv_scr_act() != ui_mainScreen) {
    return;
  }
  
  if (changeMapWidget)
  {
    // Add null checks for MAP-related UI elements
    if (ui_mapLabel1 && lv_obj_is_valid(ui_mapLabel1) && ui_mapBar0 && lv_obj_is_valid(ui_mapBar0) &&
        ui_LabelMapMax && lv_obj_is_valid(ui_LabelMapMax) && ui_LabelMapT0 && lv_obj_is_valid(ui_LabelMapT0) &&
        ui_LabelMapMid && lv_obj_is_valid(ui_LabelMapMid) && ui_LabelMapT2 && lv_obj_is_valid(ui_LabelMapT2) &&
        ui_LabelMapMin && lv_obj_is_valid(ui_LabelMapMin) && ui_mapVal0 && lv_obj_is_valid(ui_mapVal0))
    {
      if (warningSet.isTurbo)
      {
        lv_label_set_text(ui_mapLabel1, "boost");
        lv_bar_set_range(ui_mapBar0, -100, 300);
        lv_label_set_text(ui_LabelMapMax, "3");
        lv_obj_clear_flag(ui_LabelMapT0, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(ui_LabelMapMid, "1");
        lv_obj_clear_flag(ui_LabelMapT2, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(ui_LabelMapMin, "-1");
        lv_label_set_text_fmt(ui_mapVal0, "%.2f", myData.map / 100);
      }
      else
      {
        lv_label_set_text(ui_mapLabel1, "map");
        lv_bar_set_range(ui_mapBar0, -100, 0);
        lv_label_set_text(ui_LabelMapMax, "100");
        lv_obj_add_flag(ui_LabelMapT0, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(ui_LabelMapMid, "50");
        lv_obj_add_flag(ui_LabelMapT2, LV_OBJ_FLAG_HIDDEN);
        lv_label_set_text(ui_LabelMapMin, "0");
        lv_label_set_text_fmt(ui_mapVal0, "%.0f", myData.map);
      }
    }
    changeMapWidget = false;
  }

  if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE)
  {
    if (xSemaphoreTake(uiMutex, portMAX_DELAY) == pdTRUE)
    {
      // Check if main screen is active before updating UI elements
      if (ui_mainScreen == NULL || lv_scr_act() != ui_mainScreen) {
        xSemaphoreGive(uiMutex);
        xSemaphoreGive(dataMutex);
        return;
      }
      // CLT - with comprehensive null checks
      if (ui_cltBar0 && ui_cltVal0 && lv_obj_is_valid(ui_cltBar0) && lv_obj_is_valid(ui_cltVal0) && myData.clt != old_myData.clt)
      {
        lv_bar_set_value(ui_cltBar0, myData.clt, LV_ANIM_ON);
        lv_label_set_text_fmt(ui_cltVal0, "%d", myData.clt);
        if (myData.clt < warningSet.clt)
        {
          lv_obj_set_style_bg_color(ui_cltBar0, lv_color_hex(0xE6FF00), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        }
        else
        {
          lv_obj_set_style_bg_color(ui_cltBar0, lv_color_hex(0xFF0000), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        }
        old_myData.clt = myData.clt;
      }
      // IAT - with comprehensive null checks
      if (ui_iatBar0 && ui_iatVal0 && lv_obj_is_valid(ui_iatBar0) && lv_obj_is_valid(ui_iatVal0) && myData.iat != old_myData.iat)
      {
        lv_bar_set_value(ui_iatBar0, myData.iat, LV_ANIM_ON);
        lv_label_set_text_fmt(ui_iatVal0, "%d", myData.iat);
        if (myData.iat < warningSet.iat)
        {
          lv_obj_set_style_bg_color(ui_iatBar0, lv_color_hex(0xE6FF00), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        }
        else
        {
          lv_obj_set_style_bg_color(ui_iatBar0, lv_color_hex(0xFF0000), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        }
        old_myData.iat = myData.iat;
      }
      // OIL T - with comprehensive null checks
      if (ui_oilTempBar0 && ui_oilTempVal1 && lv_obj_is_valid(ui_oilTempBar0) && lv_obj_is_valid(ui_oilTempVal1) && myData.oilTemp != old_myData.oilTemp)
      {
        lv_bar_set_value(ui_oilTempBar0, myData.oilTemp, LV_ANIM_ON);
        lv_label_set_text_fmt(ui_oilTempVal1, "%d", myData.oilTemp);
        if (myData.oilTemp < warningSet.oilTemp)
        {
          lv_obj_set_style_bg_color(ui_oilTempBar0, lv_color_hex(0xE6FF00), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        }
        else
        {
          lv_obj_set_style_bg_color(ui_oilTempBar0, lv_color_hex(0xFF0000), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        }
        old_myData.oilTemp = myData.oilTemp;
      }
      // Vbat
      if (ui_vBattVal0 && myData.Vbat != old_myData.Vbat)
      {
        if (myData.Vbat < warningSet.vBatt)
        {
          lv_obj_set_style_text_color(ui_vBattVal0, lv_color_hex(0xFF0000), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        else
        {
          lv_obj_set_style_text_color(ui_vBattVal0, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
        }
        lv_label_set_text_fmt(ui_vBattVal0, "%.1f", myData.Vbat);
        old_myData.Vbat = myData.Vbat;
      }
      // Fuel level
      // FUEL LEVEL - with comprehensive null checks
      if (ui_fuelLevelBar0 && ui_fuelLevelVal0 && lv_obj_is_valid(ui_fuelLevelBar0) && lv_obj_is_valid(ui_fuelLevelVal0) && myData.fuelLevel != old_myData.fuelLevel)
      {
        lv_bar_set_value(ui_fuelLevelBar0, myData.fuelLevel, LV_ANIM_ON);
        lv_label_set_text_fmt(ui_fuelLevelVal0, "%d", myData.fuelLevel);
        if (myData.fuelLevel > 15)
        {
          lv_obj_set_style_bg_color(ui_fuelLevelBar0, lv_color_hex(0xFFFFFF), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        }
        else
        {
          lv_obj_set_style_bg_color(ui_fuelLevelBar0, lv_color_hex(0xFF0000), LV_PART_INDICATOR | LV_STATE_DEFAULT);
        }
        old_myData.fuelLevel = myData.fuelLevel;
      }
      
      // Protocol status update with debug
      static int lastProtocol = -2;  // Initialize to different value to force initial update
      static unsigned long lastProtocolUpdate = 0;
      
      // Update protocol status every 2 seconds instead of only when changed
      if (millis() - lastProtocolUpdate > 2000) {
        int currentProtocol = getCurrentProtocol();
        bool protocolRunning = isProtocolActive();
        
        
        if (ui_protocolVal) {
          if (protocolRunning && currentProtocol >= 0) {
            const char* protocolName = getProtocolName(currentProtocol);
            lv_label_set_text(ui_protocolVal, protocolName);
            lv_obj_set_style_text_color(ui_protocolVal, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
          } else if (currentProtocol >= 0) {
            // Protocol selected but not running yet
            const char* protocolName = getProtocolName(currentProtocol);
            char statusText[50];
            snprintf(statusText, sizeof(statusText), "%s (Starting)", protocolName);
            lv_label_set_text(ui_protocolVal, statusText);
            lv_obj_set_style_text_color(ui_protocolVal, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
          } else {
            lv_label_set_text(ui_protocolVal, "No Protocol");
            lv_obj_set_style_text_color(ui_protocolVal, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
          }
        }
        
        lastProtocol = currentProtocol;
        lastProtocolUpdate = millis();
      }
      
      xSemaphoreGive(uiMutex);
    }
    xSemaphoreGive(dataMutex);
  }
}

void getWarningsSet()
{
  // Add error handling for preferences initialization
  if (!preferences.begin("warn", true)) {
    // Set default values if preferences fail to initialize
    warningSet.rpm = DEF_WARN_RPM;
    warningSet.iat = DEF_WARN_IAT;
    warningSet.clt = DEF_WARN_CLT;
    warningSet.oilTemp = DEF_WARN_OIL_T;
    warningSet.oilPress = DEF_WARN_OIL_P;
    warningSet.fuelPress = DEF_WARN_FUEL_P;
    warningSet.vBatt = DEF_WARN_VBATT;
    warningSet.isTurbo = DEF_IS_TURBO;
    warningSet.ecuProtocol = DEF_ECU_PROTOCOL;
    return;
  }
  
  // Load protocol first to debug
  int savedProtocol = preferences.getInt("ecuProto", DEF_ECU_PROTOCOL);
  
  // Load values with comprehensive validation and corruption detection
  int tempRpm = preferences.getInt("rpm", DEF_WARN_RPM);
  if (tempRpm < 0 || tempRpm > 99999) {
    tempRpm = DEF_WARN_RPM;
  }
  warningSet.rpm = (tempRpm >= 100 && tempRpm <= 9999) ? tempRpm : DEF_WARN_RPM;
  
  int tempIat = preferences.getInt("iat", DEF_WARN_IAT);
  if (tempIat < -200 || tempIat > 500) {
    tempIat = DEF_WARN_IAT;
  }
  warningSet.iat = (tempIat >= -40 && tempIat <= 150) ? tempIat : DEF_WARN_IAT;
  
  int tempClt = preferences.getInt("clt", DEF_WARN_CLT);
  if (tempClt < -200 || tempClt > 500) {
    tempClt = DEF_WARN_CLT;
  }
  warningSet.clt = (tempClt >= -40 && tempClt <= 200) ? tempClt : DEF_WARN_CLT;
  
  int tempOilTemp = preferences.getInt("oilT", DEF_WARN_OIL_T);
  if (tempOilTemp < -200 || tempOilTemp > 500) {
    tempOilTemp = DEF_WARN_OIL_T;
  }
  warningSet.oilTemp = (tempOilTemp >= -40 && tempOilTemp <= 200) ? tempOilTemp : DEF_WARN_OIL_T;
  
  int tempOilPress = preferences.getInt("oilP", DEF_WARN_OIL_P);
  if (tempOilPress < -1000 || tempOilPress > 99999) {
    tempOilPress = DEF_WARN_OIL_P;
  }
  warningSet.oilPress = (tempOilPress >= 0 && tempOilPress <= 1000) ? tempOilPress : DEF_WARN_OIL_P;
  
  int tempFuelPress = preferences.getInt("fuelP", DEF_WARN_FUEL_P);
  if (tempFuelPress < -1000 || tempFuelPress > 99999) {
    tempFuelPress = DEF_WARN_FUEL_P;
  }
  warningSet.fuelPress = (tempFuelPress >= 0 && tempFuelPress <= 1000) ? tempFuelPress : DEF_WARN_FUEL_P;
  
  float tempVBatt = preferences.getFloat("vBatt", DEF_WARN_VBATT);
  if (tempVBatt < 0.0 || tempVBatt > 100.0 || isnan(tempVBatt) || isinf(tempVBatt)) {
    tempVBatt = DEF_WARN_VBATT;
  }
  warningSet.vBatt = (tempVBatt >= 8.0 && tempVBatt <= 18.0) ? tempVBatt : DEF_WARN_VBATT;
  
  warningSet.isTurbo = preferences.getBool("turbo", DEF_IS_TURBO);
  
  int tempProtocol = preferences.getInt("ecuProto", DEF_ECU_PROTOCOL);
  if (tempProtocol < 0 || tempProtocol > 10) {
    tempProtocol = DEF_ECU_PROTOCOL;
  }
  warningSet.ecuProtocol = (tempProtocol >= 0 && tempProtocol <= 2) ? tempProtocol : DEF_ECU_PROTOCOL;
  
  preferences.end();
}

// New function to validate warning settings and fix any corrupted values
void validateWarningSettings()
{
  
  bool changed = false;
  
  // Validate RPM (100-9999 range)
  if (warningSet.rpm < 100 || warningSet.rpm > 9999) {
    warningSet.rpm = DEF_WARN_RPM;
    changed = true;
  }
  
  // Validate temperatures (-40 to 200°C range)
  if (warningSet.clt < -40 || warningSet.clt > 200) {
    warningSet.clt = DEF_WARN_CLT;
    changed = true;
  }
  
  if (warningSet.iat < -40 || warningSet.iat > 150) {
    warningSet.iat = DEF_WARN_IAT;
    changed = true;
  }
  
  if (warningSet.oilTemp < -40 || warningSet.oilTemp > 200) {
    warningSet.oilTemp = DEF_WARN_OIL_T;
    changed = true;
  }
  
  // Validate pressures (0-1000 range)
  if (warningSet.oilPress < 0 || warningSet.oilPress > 1000) {
    warningSet.oilPress = DEF_WARN_OIL_P;
    changed = true;
  }
  
  if (warningSet.fuelPress < 0 || warningSet.fuelPress > 1000) {
    warningSet.fuelPress = DEF_WARN_FUEL_P;
    changed = true;
  }
  
  // Validate battery voltage (8.0-18.0V range)
  if (warningSet.vBatt < 8.0 || warningSet.vBatt > 18.0) {
    warningSet.vBatt = DEF_WARN_VBATT;
    changed = true;
  }
  
  // Validate ECU protocol (0-2 range)
  if (warningSet.ecuProtocol < 0 || warningSet.ecuProtocol > 2) {
    warningSet.ecuProtocol = DEF_ECU_PROTOCOL;
    changed = true;
  }
  
  // If any values were corrected, save the fixed settings
  if (changed) {
    updateWarningsSet();
  } else {
  }
}

void stopAllUIUpdates() {
  uiUpdatesSuspended = true;
  
  // Give a small delay to ensure any running update function completes
  vTaskDelay(pdMS_TO_TICKS(50));
}

// Process any deferred protocol changes
void processDeferredProtocolChange() {
  if (protocolChangeRequested) {
    protocolChangeRequested = false;
    warningSet.ecuProtocol = requestedProtocol;
    checkAndSwitchProtocol(); // Now safe to call since UI is not suspended
  }
}

void resumeUIUpdates() {  
  uiUpdatesSuspended = false;
  // Process any protocol changes that were deferred during screen transition
  processDeferredProtocolChange();
  
  // If we're on the settings screen, initialize it now that transitions are complete
  if (lv_scr_act() == ui_settingsScreen && ui_settingsScreen != NULL) {
    // Call settings initialization function (needs to be declared extern)
    initializeSettingsUI();
  }
}

void updateWarningsSet()
{

  // Add error handling for preferences write access
  if (!preferences.begin("warn", false)) {
    return;
  }


  if (warningSet.rpm != preferences.getInt("rpm", DEF_WARN_RPM))
  {
    preferences.putInt("rpm", warningSet.rpm);
  }
  
  if (warningSet.iat != preferences.getInt("iat", DEF_WARN_IAT))
  {
    preferences.putInt("iat", warningSet.iat);
  }
  if (warningSet.clt != preferences.getInt("clt", DEF_WARN_CLT))
  {
    preferences.putInt("clt", warningSet.clt);
  }
  if (warningSet.oilTemp != preferences.getInt("oilT", DEF_WARN_OIL_T))
  {
    preferences.putInt("oilT", warningSet.oilTemp);
  }
  if (warningSet.oilPress != preferences.getInt("oilP", DEF_WARN_OIL_P))
  {
    preferences.putInt("oilP", warningSet.oilPress);
  }
  if (warningSet.fuelPress != preferences.getInt("fuelP", DEF_WARN_FUEL_P))
  {
    preferences.putInt("fuelP", warningSet.fuelPress);
  }
  if (warningSet.vBatt != preferences.getFloat("vBatt", DEF_WARN_VBATT))
  {
    preferences.putFloat("vBatt", warningSet.vBatt);
  }
  if (warningSet.isTurbo != preferences.getBool("turbo", DEF_IS_TURBO))
  {
    preferences.putBool("turbo", warningSet.isTurbo);
  }
  if (warningSet.ecuProtocol != preferences.getInt("ecuProto", DEF_ECU_PROTOCOL))
  {
    preferences.putInt("ecuProto", warningSet.ecuProtocol);
  }
  
  
  
  // Close preferences (end() method doesn't return status)
  preferences.end();
  
  
  // Only switch protocol if explicitly called (not on every save)
}

void preInitWarnScreen(bool def)
{
  
  // Emergency safety check for severely corrupted data
  if (warningSet.rpm < -999999 || warningSet.rpm > 999999 ||
      warningSet.clt < -999 || warningSet.clt > 999 ||
      warningSet.vBatt < -99.0 || warningSet.vBatt > 99.0) {
    warningSet.rpm = DEF_WARN_RPM;
    warningSet.clt = DEF_WARN_CLT;
    warningSet.iat = DEF_WARN_IAT;
    warningSet.oilTemp = DEF_WARN_OIL_T;
    warningSet.oilPress = DEF_WARN_OIL_P;
    warningSet.fuelPress = DEF_WARN_FUEL_P;
    warningSet.vBatt = DEF_WARN_VBATT;
    warningSet.isTurbo = DEF_IS_TURBO;
    warningSet.ecuProtocol = DEF_ECU_PROTOCOL;
  }
  
  // Add null pointer checks for all UI elements to prevent crashes
  if (ui_FWValLabel != NULL && lv_obj_is_valid(ui_FWValLabel)) {
    lv_label_set_text(ui_FWValLabel, DASH_TAG);
  }
  
  if (ui_rpmWarnVal != NULL && lv_obj_is_valid(ui_rpmWarnVal)) {
    // Ensure rpm value is safe for display
    int safeRpm = (warningSet.rpm >= 0 && warningSet.rpm <= 9999) ? warningSet.rpm : DEF_WARN_RPM;
    lv_label_set_text_fmt(ui_rpmWarnVal, "%d0", safeRpm);
  }
  
  if (ui_iatWarnVal != NULL && lv_obj_is_valid(ui_iatWarnVal)) {
    int safeIat = (warningSet.iat >= -40 && warningSet.iat <= 150) ? warningSet.iat : DEF_WARN_IAT;
    lv_label_set_text_fmt(ui_iatWarnVal, "%d", safeIat);
  }
  
  if (ui_cltWarnVal != NULL && lv_obj_is_valid(ui_cltWarnVal)) {
    int safeClt = (warningSet.clt >= -40 && warningSet.clt <= 200) ? warningSet.clt : DEF_WARN_CLT;
    lv_label_set_text_fmt(ui_cltWarnVal, "%d", safeClt);
  }
  
  if (ui_oilTWarnVal != NULL && lv_obj_is_valid(ui_oilTWarnVal)) {
    int safeOilTemp = (warningSet.oilTemp >= -40 && warningSet.oilTemp <= 200) ? warningSet.oilTemp : DEF_WARN_OIL_T;
    lv_label_set_text_fmt(ui_oilTWarnVal, "%d", safeOilTemp);
  }
  
  if (ui_oilPWarnVal != NULL && lv_obj_is_valid(ui_oilPWarnVal)) {
    int safeOilPress = (warningSet.oilPress >= 0 && warningSet.oilPress <= 1000) ? warningSet.oilPress : DEF_WARN_OIL_P;
    lv_label_set_text_fmt(ui_oilPWarnVal, "%.1f", safeOilPress / 100.0);
  }
  
  if (ui_fuelPWarnVal != NULL && lv_obj_is_valid(ui_fuelPWarnVal)) {
    int safeFuelPress = (warningSet.fuelPress >= 0 && warningSet.fuelPress <= 1000) ? warningSet.fuelPress : DEF_WARN_FUEL_P;
    lv_label_set_text_fmt(ui_fuelPWarnVal, "%.1f", safeFuelPress / 100.0);
  }
  
  if (ui_vBattWarnVal != NULL && lv_obj_is_valid(ui_vBattWarnVal)) {
    float safeVBatt = (warningSet.vBatt >= 8.0 && warningSet.vBatt <= 18.0 && !isnan(warningSet.vBatt)) ? warningSet.vBatt : DEF_WARN_VBATT;
    lv_label_set_text_fmt(ui_vBattWarnVal, "%.1f", safeVBatt);
  }
  
  // Safe turbo switch handling with null check
  if (ui_turboSwitch != NULL) {
    if (warningSet.isTurbo) {
      lv_obj_add_state(ui_turboSwitch, LV_STATE_CHECKED);
    } else {
      lv_obj_clear_state(ui_turboSwitch, LV_STATE_CHECKED);
    }
  }
  
  // Protocol selection handled by dedicated buttons - no CAN switch
  
  // Update protocol selection visibility and buttons with error handling
  updateProtocolSelectionVisibility();
  
}

void setDefaultWarnSet()
{
  preferences.begin("warn", false);
  preferences.putInt("rpm", DEF_WARN_RPM);
  preferences.putInt("iat", DEF_WARN_IAT);
  preferences.putInt("clt", DEF_WARN_CLT);
  preferences.putInt("oilT", DEF_WARN_OIL_T);
  preferences.putInt("oilP", DEF_WARN_OIL_P);
  preferences.putInt("fuelP", DEF_WARN_FUEL_P);
  preferences.putFloat("vBatt", DEF_WARN_VBATT);
  preferences.putBool("turbo", DEF_IS_TURBO);
  preferences.end();
  preInitWarnScreen(true);
}

void setTurbo()
{

  warningSet.isTurbo = true;
  changeMapWidget = true;
  
  // Immediate save like CAN bus toggle
  updateWarningsSet();

}

void setNA()
{

  warningSet.isTurbo = false;
  changeMapWidget = true;
  
  // Immediate save like CAN bus toggle
  updateWarningsSet();

}

void updateProtocolSelectionVisibility()
{
  // Always show all protocol selection buttons in bottom row
  
  // Always show all protocol selection buttons (redesigned UI)
  if (ui_ecuProtocolLabel != NULL) {
    lv_obj_clear_flag(ui_ecuProtocolLabel, LV_OBJ_FLAG_HIDDEN);
  }
  
  if (ui_speeduinoProtocolButton != NULL) {
    lv_obj_clear_flag(ui_speeduinoProtocolButton, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui_speeduinoProtocolButton, LV_OBJ_FLAG_CLICKABLE);
  }
  
  if (ui_haltechProtocolButton != NULL) {
    lv_obj_clear_flag(ui_haltechProtocolButton, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui_haltechProtocolButton, LV_OBJ_FLAG_CLICKABLE);
  }
  
  if (ui_haltechProtocolLabel != NULL) {
    lv_obj_clear_flag(ui_haltechProtocolLabel, LV_OBJ_FLAG_HIDDEN);
  }
  
  if (ui_rusefiProtocolButton != NULL) {
    lv_obj_clear_flag(ui_rusefiProtocolButton, LV_OBJ_FLAG_HIDDEN);
    lv_obj_add_flag(ui_rusefiProtocolButton, LV_OBJ_FLAG_CLICKABLE);
  }
  
  if (ui_rusefiProtocolLabel != NULL) {
    lv_obj_clear_flag(ui_rusefiProtocolLabel, LV_OBJ_FLAG_HIDDEN);
  }
  
  // Update protocol button states/colors
  updateProtocolButtons();
  
  // Check if protocol needs to be switched
  checkAndSwitchProtocol();
  
}

void updateProtocolButtons()
{
  // Update button states based on selected protocol
  // TODO: Implement when UI elements are created in SquareLine Studio
  if (warningSet.ecuProtocol == 1) {
    // Haltech selected
    if (ui_haltechProtocolButton != NULL) lv_obj_add_state(ui_haltechProtocolButton, LV_STATE_CHECKED);
    if (ui_rusefiProtocolButton != NULL) lv_obj_clear_state(ui_rusefiProtocolButton, LV_STATE_CHECKED);
  } else if (warningSet.ecuProtocol == 2) {
    // RusEFI selected
    if (ui_rusefiProtocolButton != NULL) lv_obj_add_state(ui_rusefiProtocolButton, LV_STATE_CHECKED);
    if (ui_haltechProtocolButton != NULL) lv_obj_clear_state(ui_haltechProtocolButton, LV_STATE_CHECKED);
  }
}

void rpmWarnSet(bool up)
{
  if (up)
  {
    if (warningSet.rpm < 800)
    {
      warningSet.rpm += 10;
    }
  }
  else
  {
    if (warningSet.rpm > 100)
    {
      warningSet.rpm -= 10;
    }
  }
  lv_label_set_text_fmt(ui_rpmWarnVal, "%d0", warningSet.rpm);
}

void cltWarnSet(bool up)
{
  if (up)
  {
    if (warningSet.clt < 120)
    {
      warningSet.clt += 1;
    }
  }
  else
  {
    if (warningSet.clt > 0)
    {
      warningSet.clt -= 1;
    }
  }
  lv_label_set_text_fmt(ui_cltWarnVal, "%d", warningSet.clt);
}

void iatWarnSet(bool up)
{
  if (up)
  {
    if (warningSet.iat < 80)
    {
      warningSet.iat += 1;
    }
  }
  else
  {
    if (warningSet.iat > 0)
    {
      warningSet.iat -= 1;
    }
  }
  lv_label_set_text_fmt(ui_iatWarnVal, "%d", warningSet.iat);
}

void oilTWarnSet(bool up)
{
  if (up)
  {
    if (warningSet.oilTemp < 120)
    {
      warningSet.oilTemp += 1;
    }
  }
  else
  {
    if (warningSet.oilTemp > 0)
    {
      warningSet.oilTemp -= 1;
    }
  }
  lv_label_set_text_fmt(ui_oilTWarnVal, "%d", warningSet.oilTemp);
}

void oilPWarnSet(bool up)
{
  if (up)
  {
    if (warningSet.oilPress < 500)
    {
      warningSet.oilPress += 10;
    }
  }
  else
  {
    if (warningSet.oilPress > 0)
    {
      warningSet.oilPress -= 10;
    }
  }
  lv_label_set_text_fmt(ui_oilPWarnVal, "%.1f", warningSet.oilPress / 100.0);
}

void fuelPWarnSet(bool up)
{
  if (up)
  {
    if (warningSet.fuelPress < 500)
    {
      warningSet.fuelPress += 10;
    }
  }
  else
  {
    if (warningSet.fuelPress > 100)
    {
      warningSet.fuelPress -= 10;
    }
  }
  lv_label_set_text_fmt(ui_fuelPWarnVal, "%.1f", warningSet.fuelPress / 100.0);
}

void vBattWarnSet(bool up)
{
  if (up)
  {
    if (warningSet.vBatt < 16)
    {
      warningSet.vBatt += 0.1;
    }
  }
  else
  {
    if (warningSet.vBatt > 5)
    {
      warningSet.vBatt -= 0.1;
    }
  }
  lv_label_set_text_fmt(ui_vBattWarnVal, "%.1f", warningSet.vBatt);
}

void benchScreenSetup()
{
  if (canEngineConfig)
  {
    lv_obj_clear_flag(ui_EngSetup, LV_OBJ_FLAG_HIDDEN);
  }
}

void setCheckBoxDisplacement()
{
  switch (engineConfig.displacement)
  {
  case 48:
    lv_obj_add_state(ui_CheckboxDisp48, LV_STATE_CHECKED);
    break;
  case 53:
    lv_obj_add_state(ui_CheckboxDisp53, LV_STATE_CHECKED);
    break;
  case 57:
    lv_obj_add_state(ui_CheckboxDisp57, LV_STATE_CHECKED);
    break;
  case 60:
    lv_obj_add_state(ui_CheckboxDisp60, LV_STATE_CHECKED);
    break;
  case 62:
    lv_obj_add_state(ui_CheckboxDisp62, LV_STATE_CHECKED);
    break;
  case 70:
    lv_obj_add_state(ui_CheckboxDisp70, LV_STATE_CHECKED);
    break;
  default:
    lv_obj_add_state(ui_CheckboxDisp48, LV_STATE_CHECKED);
    engineConfig.displacement = 48;
  }
}

void setCheckBoxTrigger()
{
  switch (engineConfig.trigger)
  {
  case 24:
    lv_obj_add_state(ui_CheckboxTrig24, LV_STATE_CHECKED);
    break;
  case 58:
    lv_obj_add_state(ui_CheckboxTrig58, LV_STATE_CHECKED);
    break;
  default:
    lv_obj_add_state(ui_CheckboxTrig24, LV_STATE_CHECKED);
    engineConfig.trigger = 24;
  }
}

void setCheckBoxCamshape()
{
  switch (engineConfig.camshape)
  {
  case 1:
    lv_obj_add_state(ui_CheckboxCamshape1, LV_STATE_CHECKED);
    break;
  case 2:
    lv_obj_add_state(ui_CheckboxCamshape2, LV_STATE_CHECKED);
    break;
  case 4:
    lv_obj_add_state(ui_CheckboxCamshape4, LV_STATE_CHECKED);
    break;
  default:
    lv_obj_add_state(ui_CheckboxCamshape1, LV_STATE_CHECKED);
    engineConfig.camshape = 1;
  }
}

void engineSettingScreenSettup()
{
  setCheckBoxDisplacement();
  setCheckBoxTrigger();
  setCheckBoxCamshape();
}

void clearEngConf()
{
  clearCheckBoxDisplacement();
  clearCheckBoxTrig();
  clearCheckBoxCamS();
  checkEngineConfig = true;
}

void engSet()
{
  // uint8_t data[] = { 0x66, 0x00, 0x00, 0x00, 0x00 };
  uint8_t data[] = {(uint8_t)bench_test_magic_numbers_e::BENCH_HEADER, 0x00, 0x00, 0x00, 0x00};
  // 0x77000E 0x66 0x00 displ trigg camshape  -- setup engine configuraton
  data[2] = engineConfig.displacement;
  data[3] = engineConfig.trigger;
  data[4] = engineConfig.camshape;
  // can.send(0x77000E, data, sizeof(data), true);
  can.send((uint32_t)bench_test_packet_ids_e::ECU_CAN_BUS_SETTINGS_CONTROL, data, sizeof(data), true);
  checkEngineConfig = true;
}

void clearCheckBoxDisplacement()
{
  lv_obj_clear_state(ui_CheckboxDisp48, LV_STATE_CHECKED);
  lv_obj_clear_state(ui_CheckboxDisp53, LV_STATE_CHECKED);
  lv_obj_clear_state(ui_CheckboxDisp57, LV_STATE_CHECKED);
  lv_obj_clear_state(ui_CheckboxDisp60, LV_STATE_CHECKED);
  lv_obj_clear_state(ui_CheckboxDisp62, LV_STATE_CHECKED);
  lv_obj_clear_state(ui_CheckboxDisp70, LV_STATE_CHECKED);
}

void clearCheckBoxTrig()
{
  lv_obj_clear_state(ui_CheckboxTrig24, LV_STATE_CHECKED);
  lv_obj_clear_state(ui_CheckboxTrig58, LV_STATE_CHECKED);
}

void clearCheckBoxCamS()
{
  lv_obj_clear_state(ui_CheckboxCamshape1, LV_STATE_CHECKED);
  lv_obj_clear_state(ui_CheckboxCamshape2, LV_STATE_CHECKED);
  lv_obj_clear_state(ui_CheckboxCamshape4, LV_STATE_CHECKED);
}

void setEngDisp(int engDisp)
{
  clearCheckBoxDisplacement();
  engineConfig.displacement = engDisp;
  setCheckBoxDisplacement();
}

void setEngTrig(int trig)
{
  clearCheckBoxTrig();
  engineConfig.trigger = trig;
  setCheckBoxTrigger();
}

void setEngCamS(int cams)
{
  clearCheckBoxCamS();
  engineConfig.camshape = cams;
  setCheckBoxCamshape();
}

// Protocol status functions
int getCurrentProtocol()
{
  return warningSet.ecuProtocol;  // Return actual protocol setting
}

const char* getProtocolName(int protocol)
{
  switch (protocol) {
    case 0: return "Speeduino";
    case 1: return "Haltech";
    case 2: return "RusEFI";
    default: return "Unknown";
  }
}

bool isProtocolActive()
{
  return protocolTaskRunning;
}

// Initialize protocol status display
void initializeProtocolStatus() {
  
  // Force protocol status update on next slowUpdate cycle
  static int lastProtocol = -2; // This will be reset in slowUpdate
  if (ui_protocolVal) {
    lv_label_set_text(ui_protocolVal, "Starting...");
    lv_obj_set_style_text_color(ui_protocolVal, lv_color_hex(0xFFFFFF), LV_PART_MAIN | LV_STATE_DEFAULT);
  }
}
