#ifndef HALTECH_CAN_H
#define HALTECH_CAN_H

#include <Arduino.h>
#include "../../config.h"
#include "../../twai_lib.h"
#include "../../mutex.h"
#include <Ticker.h>

// Haltech CAN communication class
class HaltechCAN {
private:
    ESP32S3_TWAI* can;
    bool initialized = false;
    
public:
    HaltechCAN(ESP32S3_TWAI* canInstance);
    
    bool initialize();
    void startUpdateTickers();
    void processCANMessage(uint32_t id, uint8_t* data, uint8_t length, bool extended);
    bool isInitialized() { return initialized; }
};

// Task function declaration
void TaskHaltechCANReceiver(void *pvParameters);

extern HaltechCAN haltech;

#endif // HALTECH_CAN_H