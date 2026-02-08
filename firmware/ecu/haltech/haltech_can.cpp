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
#ifdef DEBUG
    static uint32_t lastDebugPrint = 0;
    if (millis() - lastDebugPrint > 5000) {
        Serial.printf("Haltech CAN Message ID: 0x%X, Length: %d\n", id, length);
        lastDebugPrint = millis();
    }
#endif
    
    // Process Haltech CAN data packets based on provided protocol
    if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
        switch (id) {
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

    // Settings already loaded in memory - don't reload to avoid race condition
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