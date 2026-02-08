#pragma once

#include "ui.h"
#include "config.h"
#include "twai_lib.h"
#include "mutex.h"
#include <Ticker.h>
#include <Preferences.h>
#include "build_info.h"
#include "can_common.h"
#include "lvgl.h" // For lv_event_t

#ifdef ECU_SPEEDUINO
//#include "ecu/speeduino/speeduino_comm.h" // Temporarily commented out
//extern SpeeduinoComm speeduinoECU; // Temporarily commented out
#endif

#ifdef ECU_RUSEFI
#include "ecu/rusefi/rusefi_can.h"
#endif

#ifdef ECU_HALTECH
// Haltech functionality integrated into updaters.cpp
#endif

// Updaters tikers
#define PERIOD_FAST_MS 20
#define PERIOD_MID_MS 200
#define PERIOD_SLOW_MS 800
#define PERIOD_HEARTBEAT_MS 500


#define DEF_WARN_RPM 600
#define DEF_WARN_OIL_P 180
#define DEF_WARN_FUEL_P 250
#define DEF_WARN_OIL_T 110
#define DEF_WARN_CLT 102
#define DEF_WARN_IAT 40
#define DEF_WARN_VBATT 12.5
#define DEF_IS_TURBO false
#define DEF_ECU_PROTOCOL 0  // 0=Speeduino Serial, 1=Haltech CAN, 2=RusEFI CAN - Default to Speeduino


typedef struct struct_message {
  int rpm;
  int speed;
  int clt;
  int iat;
  int oilTemp;
  int fuelLevel;
  float afr;
  float Vbat;
  float map;
  float oilPress;
  float fuelPress;
  // Haltech additional variables
  float tps;           // Throttle Position Sensor
  int triggerError;    // Trigger error count
  bool dfco;           // Decel Fuel Cut Off
  bool launch;         // Launch control
  bool airCon;         // Air conditioning
  bool fan;            // Radiator fan
  bool rev;            // Rev limiter
  float adv;           // Ignition advance
  // bool mainRelay;
  // bool fuelPump;
  // bool fan1;
  // bool fan2;
} struct_message;

typedef struct warning_set {
  int rpm;
  int clt;
  int iat;
  int oilTemp;
  int oilPress;
  int fuelPress;
  bool isTurbo;
  float vBatt;
  int ecuProtocol;      // 0=Speeduino Serial, 1=Haltech CAN 1Mbit, 2=RusEFI CAN 500Mbit
} warning_set;

typedef struct engine_set {
  uint8_t displacement;
  uint8_t trigger;
  uint8_t camshape;
} engine_set;

extern struct_message myData;
extern struct_message old_myData;
extern warning_set warningSet;
extern engine_set engineConfig;
extern bool changeMapWidget;
extern bool canEngineConfig;
extern bool checkEngineConfig;
extern bool uiUpdatesSuspended; // Global flag to suspend UI updates during transitions

extern ESP32S3_TWAI can;
extern Preferences preferences;

// ECU task functions with C++ linkage
#ifdef ECU_RUSEFI
  void TaskRusEFICANReceiver(void *pvParameters);
#endif
#ifdef ECU_HALTECH
  void TaskHaltechCANReceiver(void *pvParameters);
#endif

#ifdef __cplusplus
extern "C" {
#endif

  void TaskCANReceiver(void *pvParameters);
  void TaskHeartbeat(void *pvParameters);
#ifdef ECU_SPEEDUINO
  void TaskSpeeduinoReceiver(void *pvParameters);
#endif
  void fastUpdate();
  void midUpdate();
  void slowUpdate();

  void getWarningsSet();
  void updateWarningsSet();
  void preInitWarnScreen(bool def = false);
  void validateWarningSettings(); // New function for setting validation
  void setDefaultWarnSet();
  void setTurbo();
  void setNA();
  void updateProtocolSelectionVisibility();
  void updateProtocolButtons();
  void stopAllUIUpdates(); // Stop all UI ticker updates safely
  void resumeUIUpdates(); // Resume UI ticker updates
  void processDeferredProtocolChange(); // Process protocol changes deferred during screen transitions
  
  // External UI function declarations
  extern void initializeSettingsUI(); // Initialize settings screen UI
  
  // Protocol selection functions
  void setSpeeduinoProtocol(lv_event_t *e);
  void setHaltechProtocol(lv_event_t *e);
  void setRusEFIProtocol(lv_event_t *e);
  void checkAndSwitchProtocol();
  void startECUTask();
  
  void rpmWarnSet(bool up);
  void cltWarnSet(bool up);
  void iatWarnSet(bool up);
  void oilTWarnSet(bool up);
  void oilPWarnSet(bool up);
  void fuelPWarnSet(bool up);
  void vBattWarnSet(bool up);
  void benchScreenSetup();
  void engineSettingScreenSettup();
  void engSet();
  void setEngDisp(int engDisp);
  void setCheckBoxDisplacement();
  void setCheckBoxTrigger();
  void setCheckBoxCamshape();
  void setEngTrig(int trig);
  void setEngCamS(int cams);
  void clearEngConf();
  void clearCheckBoxDisplacement();
  void clearCheckBoxTrig();
  void clearCheckBoxCamS();
  
  // Protocol status functions
  int getCurrentProtocol();
  const char* getProtocolName(int protocol);
  bool isProtocolActive();
  void initializeProtocolStatus();

#ifdef __cplusplus
} /*extern "C"*/
#endif
