#include "speeduino_comm.h"
#include "../../config.h"

#ifdef ECU_SPEEDUINO

// Uncomment to enable debug prints
#ifndef DEBUG
#define DEBUG
#endif

SpeeduinoComm::SpeeduinoComm(HardwareSerial *serialPort) {
  serial = serialPort;
}

void SpeeduinoComm::begin(unsigned long baudRate) {
  // Configure Serial2 with custom pins to avoid display conflicts
  // For Waveshare S3 LCD7: GPIO17/18 are used by display (LCD_PIN_DATA_B3/B2)
  // Using configured pins from config.h
  serial->begin(baudRate, SERIAL_8N1, SPEEDUINO_SERIAL_RX_PIN,
                SPEEDUINO_SERIAL_TX_PIN);

  // Use same timeout as working example
  serial->setTimeout(20);


  // Initialize ECU data
  ecuData = ECUData();
  lastRequest = 0;
  waitingForResponse = false;

}

void SpeeduinoComm::update() {
  unsigned long currentTime = millis();

  // Request data every 15ms for faster response (matching working example)
  if (currentTime - lastRequest > 15) {
    ::requestData(20); // Use global requestData directly

    // Parse data directly after request (like working example)
    ecuData.rpm = getWord(14);
    ecuData.map = getWord(4);
    ecuData.afr = getByte(10);
    ecuData.tps = getByte(24) / 2.0;
    ecuData.ignitionAngle = (int8_t)getByte(23);
    ecuData.coolantTemp = getByte(7) - 40;
    ecuData.intakeTemp = getByte(6) - 40;
    ecuData.batteryVoltage = getByte(9);
    ecuData.injectorDuty = getByte(20);
    ecuData.baroPressure = getWord(40);
    ecuData.fuelPressure = getByte(103);
    ecuData.oilPressure = getByte(104);

    // Get VSS (Vehicle Speed Sensor) data from ECU
    ecuData.speed = getWord(100); // VSS data from offset 100

    // Status flags
    // ecuData.engineSync = getBit(31, 7);
    // ecuData.aseActive = getBit(2, 2);
    // ecuData.wueActive = getBit(2, 3);
    // ecuData.revLimit = getBit(31, 2);
    // ecuData.launchActive = getBit(31, 0);
    // ecuData.acOn = getBit(122, 1);
    // ecuData.fanOn = getBit(106, 3);
    // ecuData.dfcoActive = getBit(1, 4);

    // Calculate derived values
    // ecuData.engineRunning = (ecuData.rpm > 100);
    // VSS data is now read directly from ECU offset 100
    // ecuData.fuelLevel = 75;

    // Set data as valid and update timestamp
    ecuData.dataValid = true;
    ecuData.lastUpdate = currentTime;

    lastRequest = currentTime;
  }

  // Debug komunikasi setiap 10 detik
  static uint32_t last_comm_debug = 0;
  if (currentTime - last_comm_debug > 10000) {
    last_comm_debug = currentTime;
  }
}

// Global helper functions implementation (matching working example)
void requestData(uint16_t timeout) {
  Serial2.setTimeout(timeout);

  while (Serial2.available())
    Serial2.read(); // Flush buffer

  Serial2.write('n');

  uint32_t start = millis();
  uint32_t end = start;
  while (Serial2.available() < 3 && (end - start) < timeout) {
    end = millis();
  }

  if (end - start < timeout && Serial2.available() >= 3) {
    Serial2.read(); // 'n'
    Serial2.read(); // 0x32
    uint8_t dataLen = Serial2.read();
    if (dataLen <= DATA_LEN) {
      Serial2.readBytes(buffer, dataLen);
      // Debug: Print successful data read
      static uint32_t lastDebugPrint = 0;
      if (millis() - lastDebugPrint > 5000) { // Print every 5 seconds
        lastDebugPrint = millis();
      }
    } else {
    }
  } else {
    // Debug: Print timeout or no data
    static uint32_t lastTimeoutPrint = 0;
    if (millis() - lastTimeoutPrint > 10000) { // Print every 10 seconds
      lastTimeoutPrint = millis();
    }
  }
}

bool getBit(uint16_t address, uint8_t bit) {
  if (address < DATA_LEN) {
    return bitRead(buffer[address], bit);
  }
  return false;
}

uint8_t getByte(uint16_t address) {
  if (address < DATA_LEN) {
    return buffer[address];
  }
  return 0;
}

uint16_t getWord(uint16_t address) {
  if (address < DATA_LEN - 1) {
    return makeWord(buffer[address + 1], buffer[address]);
  }
  return 0;
}

void SpeeduinoComm::parseRealTimeData() {
  // Parse data using the global helper functions
  ecuData.rpm = getWord(14);                   // RPM at bytes 14-15
  ecuData.map = getWord(4);                    // MAP at bytes 4-5
  ecuData.afr = getByte(10);                   // AFR at byte 10
  ecuData.tps = getByte(24) / 2;               // TPS at byte 24, divide by 2
  ecuData.ignitionAngle = (int8_t)getByte(23); // Advance at byte 23
  ecuData.coolantTemp = getByte(7) - 40;       // CLT (assuming standard offset)
  ecuData.intakeTemp = getByte(6) - 40;        // IAT (assuming standard offset)
  ecuData.batteryVoltage = getByte(9);         // Battery voltage
  ecuData.injectorDuty = getByte(20);          // Injector pulse width
  ecuData.baroPressure = getWord(40);  // Barometric pressure at bytes 40-41
  ecuData.fuelPressure = getByte(103); // Fuel pressure
  ecuData.oilPressure = getByte(104);  // Oil pressure

  // Get VSS (Vehicle Speed Sensor) data from ECU
  ecuData.speed = getWord(100); // VSS data from offset 100

  // Status flags using global getBit function
  ecuData.engineSync = getBit(31, 7);   // Sync status
  ecuData.aseActive = getBit(2, 2);     // ASE (After Start Enrichment)
  ecuData.wueActive = getBit(2, 3);     // WUE (Warm Up Enrichment)
  ecuData.revLimit = getBit(31, 2);     // REV limiter
  ecuData.launchActive = getBit(31, 0); // LAUNCH control
  ecuData.acOn = getByte(122) > 0;      // AC status
  ecuData.fanOn = getBit(106, 3);       // FAN status
  ecuData.dfcoActive = getBit(1, 4);    // DFCO (Decel Fuel Cut Off)

  // Calculate derived values
  ecuData.engineRunning = (ecuData.rpm > 100);
  // VSS data is now read directly from ECU offset 100
  ecuData.fuelLevel = 75; // Simulated

  // Set data as valid and update timestamp
  ecuData.dataValid = true;
  ecuData.lastUpdate = millis();
  waitingForResponse = false;

  // Debug parsed values setiap 2 detik
  static uint32_t last_parse_debug = 0;
  if (millis() - last_parse_debug > 2000) {
    last_parse_debug = millis();
  }
}

bool SpeeduinoComm::validateChecksum(uint8_t *buffer, size_t length) {
  // Simple checksum validation (implement based on Speeduino protocol)
  // For now, just return true
  return true;
}

bool SpeeduinoComm::isDataAvailable() {
  unsigned long currentTime = millis();
  unsigned long dataAge = currentTime - ecuData.lastUpdate;
  bool available = ecuData.dataValid && (dataAge < 2000);

  // Debug output setiap 3 detik untuk troubleshooting
  static uint32_t last_debug = 0;
  if (currentTime - last_debug > 3000) {
    last_debug = currentTime;
  }

  return available;
}

ECUData SpeeduinoComm::getData() { return ecuData; }

#endif // ECU_SPEEDUINO
