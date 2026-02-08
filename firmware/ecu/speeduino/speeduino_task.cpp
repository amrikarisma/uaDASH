#ifdef ECU_SPEEDUINO
void TaskSpeeduinoReceiver(void *pvParameters) {
  Ticker updateUiFast;
  Ticker updateUiMid;
  Ticker updateUiSlow;

  // Settings already loaded in memory - don't reload to avoid race condition
  changeMapWidget = true;
  canEngineConfig = false;
  checkEngineConfig = true;

#ifdef DEBUG
  Serial.println("TaskSpeeduinoReceiver init");
#endif

  // Initialize Speeduino communication
  speeduinoECU.begin(115200);
  
  updateUiFast.attach_ms(PERIOD_FAST_MS, fastUpdate);
  updateUiMid.attach_ms(PERIOD_MID_MS, midUpdate);
  updateUiSlow.attach_ms(PERIOD_SLOW_MS, slowUpdate);

  while (1) {
    // Update Speeduino ECU communication
    speeduinoECU.update();
    
    // Copy Speeduino data to global struct_message format
    if (speeduinoECU.isDataAvailable()) {
      if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
        ECUData ecuData = speeduinoECU.getData();
        
        // Map Speeduino data to struct_message format
        myData.rpm = ecuData.rpm;
        myData.speed = ecuData.speed;
        myData.clt = ecuData.coolantTemp;
        myData.iat = ecuData.intakeTemp;
        myData.oilTemp = 85; // Simulated - Speeduino may not have oil temp
        myData.fuelLevel = ecuData.fuelLevel;
        myData.afr = ecuData.afr / 10.0; // Convert back to float
        myData.Vbat = ecuData.batteryVoltage / 10.0; // Convert back to float
        myData.map = ecuData.map / 100.0; // Convert kPa to bar
        myData.oilPress = ecuData.oilPressure; 
        myData.fuelPress = ecuData.fuelPressure;
        
#ifdef DEBUG
        static uint32_t lastSpeeduinoDebug = 0;
        if (millis() - lastSpeeduinoDebug > 3000) {
          Serial.printf("Speeduino Data - RPM: %d, MAP: %.2f, TPS: %d, CLT: %d\n", 
                        ecuData.rpm, myData.map, ecuData.tps, ecuData.coolantTemp);
          lastSpeeduinoDebug = millis();
        }
#endif
        
        xSemaphoreGive(dataMutex);
      }
    }
    
    vTaskDelay(pdMS_TO_TICKS(20)); // 20ms delay for Speeduino communication
  }
}
#endif