#ifndef SPEEDUINO_COMM_H
#define SPEEDUINO_COMM_H

#include <Arduino.h>
#include <HardwareSerial.h>

// Global communication buffer and constants
#define DATA_LEN 300
static uint8_t buffer[DATA_LEN];

// ECU Data structure
struct ECUData {
    uint16_t rpm = 0;              // Engine RPM
    uint8_t tps = 0;               // Throttle Position Sensor (%)
    uint8_t coolantTemp = 0;       // Coolant Temperature (°C)
    uint8_t intakeTemp = 0;        // Intake Air Temperature (°C)
    uint16_t map = 0;              // Manifold Absolute Pressure (kPa)
    uint8_t batteryVoltage = 0;    // Battery Voltage (V * 10)
    uint8_t afr = 0;               // Air/Fuel Ratio (AFR * 10)
    uint8_t ignitionAngle = 0;     // Ignition Timing (degrees)
    uint16_t injectorDuty = 0;     // Injector Duty Cycle (% * 10)
    uint8_t speed = 0;             // Vehicle Speed (km/h)
    uint16_t fuelLevel = 0;        // Fuel Level (%)
    uint8_t fuelPressure = 0;      // Fuel Pressure (kPa)
    uint8_t oilPressure = 0;       // Oil Pressure (kPa)
    uint16_t baroPressure = 0;     // Barometric Pressure (kPa)
    bool engineRunning = false;    // Engine status
    bool dataValid = false;        // Data validity flag
    unsigned long lastUpdate = 0;  // Last update timestamp
    
    // Status flags for indicators
    bool engineSync = false;       // Engine sync status
    bool acOn = false;             // AC status
    bool aseActive = false;        // After Start Enrichment
    bool wueActive = false;        // Warm Up Enrichment
    bool revLimit = false;         // Rev limiter active
    bool launchActive = false;     // Launch control active
    bool fanOn = false;            // Cooling fan status
    bool dfcoActive = false;       // Decel Fuel Cut Off
};

class SpeeduinoComm {
private:
    HardwareSerial* serial;
    ECUData ecuData;
    unsigned long lastRequest = 0;
    unsigned long requestInterval = 100; // Request data every 100ms
    bool waitingForResponse = false;
    unsigned long responseTimeout = 20;   // 20ms timeout (matching working example)
    
    // Speeduino serial commands
    static const uint8_t CMD_GET_STATUS = 'A';
    static const uint8_t CMD_GET_RT_DATA = 'n';
    static const uint8_t CMD_GET_PAGE = 'r';
    
    // Response parsing
    void parseStatusResponse(uint8_t* buffer, size_t length);
    void parseRealTimeData();
    bool validateChecksum(uint8_t* buffer, size_t length);
    
public:
    SpeeduinoComm(HardwareSerial* serialPort = &Serial2);
    
    void begin(unsigned long baudRate = 115200);
    void update();
    bool isDataAvailable();
    ECUData getData();
    
    // Individual parameter getters
    uint16_t getRPM() { return ecuData.rpm; }
    uint8_t getTPS() { return ecuData.tps; }
    uint8_t getCoolantTemp() { return ecuData.coolantTemp; }
    uint8_t getIntakeTemp() { return ecuData.intakeTemp; }
    uint16_t getMAP() { return ecuData.map; }
    float getBatteryVoltage() { return ecuData.batteryVoltage / 10.0; }
    float getAFR() { return ecuData.afr / 10.0; }
    uint8_t getIgnitionAngle() { return ecuData.ignitionAngle; }
    float getInjectorDuty() { return ecuData.injectorDuty / 10.0; }
    uint8_t getSpeed() { return ecuData.speed; }
    uint16_t getFuelLevel() { return ecuData.fuelLevel; }
    uint8_t getFuelPressure() { return ecuData.fuelPressure; }
    uint8_t getOilPressure() { return ecuData.oilPressure; }
    bool isEngineRunning() { return ecuData.engineRunning; }
    bool isDataValid() { return ecuData.dataValid; }
    unsigned long getLastUpdate() { return ecuData.lastUpdate; }
    
    // Settings
    void setRequestInterval(unsigned long interval) { requestInterval = interval; }
    void setResponseTimeout(unsigned long timeout) { responseTimeout = timeout; }
};

// Global helper functions (matching working example)
void requestData(uint16_t timeout = 20);
bool getBit(uint16_t address, uint8_t bit);
uint8_t getByte(uint16_t address);
uint16_t getWord(uint16_t address);

#endif // SPEEDUINO_COMM_H