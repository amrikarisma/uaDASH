#include "haltech_can.h"
#include "../../updaters.h"

HaltechCAN haltech(&can);

HaltechCAN::HaltechCAN(ESP32S3_TWAI* canInstance) {
    can = canInstance;
}

bool HaltechCAN::initialize() {
    bool ret = false;
#ifdef DEBUG
    Serial.println("Haltech CAN initialization starting...");
#endif

    while (!ret) {
        ret = can->init();
#ifdef DEBUG
        Serial.printf("can.init : %s\n", ret ? "OK" : "FAIL");
#endif
    }

    ret = can->alertConfigure();
#ifdef DEBUG
    Serial.printf("can.alertConfigure : %s\n", ret ? "OK" : "FAIL");
#endif

    initialized = ret;
    return ret;
}

void HaltechCAN::startUpdateTickers() {
    static Ticker updateUiFast;
    static Ticker updateUiMid; 
    static Ticker updateUiSlow;
    
    updateUiFast.attach_ms(PERIOD_FAST_MS, fastUpdate);
    updateUiMid.attach_ms(PERIOD_MID_MS, midUpdate);
    updateUiSlow.attach_ms(PERIOD_SLOW_MS, slowUpdate);
    
#ifdef DEBUG
    Serial.println("Haltech CAN UI update tickers started");
#endif
}

void HaltechCAN::processCANMessage(uint32_t id, uint8_t* data, uint8_t length, bool extended) {
    // TODO: Implement Haltech CAN protocol parsing
    // This is a placeholder for Haltech-specific CAN message processing
    
#ifdef DEBUG
    static uint32_t lastDebugPrint = 0;
    if (millis() - lastDebugPrint > 5000) {
        Serial.printf("Haltech CAN Message ID: 0x%X, Length: %d\n", id, length);
        lastDebugPrint = millis();
    }
#endif
    
    // Process Haltech CAN data packets
    if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
        switch (id) {
        // TODO: Add Haltech-specific CAN IDs and data parsing
        case 0x360: // Example Haltech CAN ID for RPM
            // myData.rpm = parse_haltech_rpm(data);
            break;
        case 0x361: // Example Haltech CAN ID for sensors
            // myData.clt = parse_haltech_clt(data);
            // myData.iat = parse_haltech_iat(data);
            break;
        default:
            // Unknown message - ignore for now
            break;
        }
        xSemaphoreGive(dataMutex);
    }
}

void TaskHaltechCANReceiver(void *pvParameters) {
    uint32_t id;
    uint8_t data[8];
    uint8_t length;
    bool extended;

    getWarningsSet();
    changeMapWidget = true;
    canEngineConfig = false;
    checkEngineConfig = false; // Haltech doesn't use engine config broadcast

#ifdef DEBUG
    Serial.println("TaskHaltechCANReceiver init");
#endif

    // Initialize Haltech CAN
    if (!haltech.initialize()) {
#ifdef DEBUG
        Serial.println("Failed to initialize Haltech CAN!");
#endif
        vTaskDelete(NULL);
        return;
    }

    // Start UI update tickers
    haltech.startUpdateTickers();

    while (1) {
        // Check if CAN message is received
        if (can.getAlerts()) {
            // One or more messages received. Handle all.
            while (can.receive(&id, data, &length, &extended)) {
                haltech.processCANMessage(id, data, length, extended);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}