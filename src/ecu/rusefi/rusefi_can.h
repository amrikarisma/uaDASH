#ifndef RUSEFI_CAN_H
#define RUSEFI_CAN_H

#include <Arduino.h>
#include "../../config.h"
#include "../../twai_lib.h"
#include "../../mutex.h"
#include <Ticker.h>

// RusEFI CAN communication class
class RusEFICAN {
private:
    ESP32S3_TWAI* can;
    bool initialized = false;
    
public:
    RusEFICAN(ESP32S3_TWAI* canInstance);
    
    bool initialize();
    void startUpdateTickers();
    void processCANMessage(uint32_t id, uint8_t* data, uint8_t length, bool extended);
    bool isInitialized() { return initialized; }
};

// Task function declaration
void TaskRusEFICANReceiver(void *pvParameters);

extern RusEFICAN rusEFI;

#endif // RUSEFI_CAN_H