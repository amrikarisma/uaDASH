#include "rusefi_can.h"
#include "../../updaters.h"

RusEFICAN rusEFI(&can);

RusEFICAN::RusEFICAN(ESP32S3_TWAI* canInstance) {
    can = canInstance;
}

bool RusEFICAN::initialize() {
    bool ret = false;
#ifdef DEBUG
    Serial.println("RusEFI CAN initialization starting...");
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

void RusEFICAN::startUpdateTickers() {
    static Ticker updateUiFast;
    static Ticker updateUiMid; 
    static Ticker updateUiSlow;
    
    updateUiFast.attach_ms(PERIOD_FAST_MS, fastUpdate);
    updateUiMid.attach_ms(PERIOD_MID_MS, midUpdate);
    updateUiSlow.attach_ms(PERIOD_SLOW_MS, slowUpdate);
    
#ifdef DEBUG
    Serial.println("RusEFI CAN UI update tickers started");
#endif
}

void RusEFICAN::processCANMessage(uint32_t id, uint8_t* data, uint8_t length, bool extended) {
    if (extended && checkEngineConfig) {
#ifdef DEBUG
        Serial.printf("receive ext: %s\n", extended ? "yes" : "no");
#endif
        if (id == (uint32_t)bench_test_packet_ids_e::ECU_CONFIG_BROADCAST) {
            if (data[0] == (uint8_t)bench_test_magic_numbers_e::BENCH_HEADER) {
                canEngineConfig = true;
                checkEngineConfig = false;
                engineConfig.displacement = data[2];
                engineConfig.trigger = data[3];
                engineConfig.camshape = data[4];
            }
        }
    }
    
    // Process RusEFI CAN data packets
    if (xSemaphoreTake(dataMutex, portMAX_DELAY) == pdTRUE) {
        switch (id) {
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

void TaskRusEFICANReceiver(void *pvParameters) {
    uint32_t id;
    uint8_t data[8];
    uint8_t length;
    bool extended;

    // Settings already loaded in memory - don't reload to avoid race condition
    changeMapWidget = true;
    canEngineConfig = false;
    checkEngineConfig = true;

#ifdef DEBUG
    Serial.println("TaskRusEFICANReceiver init");
#endif

    // Initialize RusEFI CAN
    if (!rusEFI.initialize()) {
#ifdef DEBUG
        Serial.println("Failed to initialize RusEFI CAN!");
#endif
        vTaskDelete(NULL);
        return;
    }

    // Start UI update tickers
    rusEFI.startUpdateTickers();

    while (1) {
        // Check if CAN message is received
        if (can.getAlerts()) {
            // One or more messages received. Handle all.
            while (can.receive(&id, data, &length, &extended)) {
                rusEFI.processCANMessage(id, data, length, extended);
            }
        }
        vTaskDelay(pdMS_TO_TICKS(5));
    }
}