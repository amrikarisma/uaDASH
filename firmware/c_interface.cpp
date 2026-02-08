#include "c_interface.h"
#include "updaters.h"
#include "lvgl.h"

// C-compatible wrapper functions that call the actual C++ implementations


extern "C" void setSpeeduinoProtocol_C(void* e) {
    setSpeeduinoProtocol((lv_event_t*)e);
}

extern "C" void setHaltechProtocol_C(void* e) {
    setHaltechProtocol((lv_event_t*)e);
}

extern "C" void setRusEFIProtocol_C(void* e) {
    setRusEFIProtocol((lv_event_t*)e);
}

extern "C" void rpmWarnSetPlus_C(void* e) {
    rpmWarnSetPlus((lv_event_t*)e);
}

extern "C" void rpmWarnSetMinus_C(void* e) {
    rpmWarnSetMinus((lv_event_t*)e);
}

extern "C" void cltWarnSetPlus_C(void* e) {
    cltWarnSetPlus((lv_event_t*)e);
}

extern "C" void cltWarnSetMinus_C(void* e) {
    cltWarnSetMinus((lv_event_t*)e);
}

extern "C" void iatWarnSetPlus_C(void* e) {
    iatWarnSetPlus((lv_event_t*)e);
}

extern "C" void iatWarnSetMinus_C(void* e) {
    iatWarnSetMinus((lv_event_t*)e);
}

extern "C" void oilTWarnSetPlus_C(void* e) {
    oilTWarnSetPlus((lv_event_t*)e);
}

extern "C" void oilTWarnSetMinus_C(void* e) {
    oilTWarnSetMinus((lv_event_t*)e);
}

extern "C" void oilPWarnSetPlus_C(void* e) {
    oilPWarnSetPlus((lv_event_t*)e);
}

extern "C" void oilPWarnSetMinus_C(void* e) {
    oilPWarnSetMinus((lv_event_t*)e);
}

extern "C" void fuelPWarnSetPlus_C(void* e) {
    fuelPWarnSetPlus((lv_event_t*)e);
}

extern "C" void fuelPWarnSetMinus_C(void* e) {
    fuelPWarnSetMinus((lv_event_t*)e);
}

extern "C" void vBattWarnSetPlus_C(void* e) {
    vBattWarnSetPlus((lv_event_t*)e);
}

extern "C" void vBattWarnSetMinus_C(void* e) {
    vBattWarnSetMinus((lv_event_t*)e);
}

extern "C" void setTurbo_C(void* e) {
    setTurbo(); // No parameters needed
}

extern "C" void setNA_C(void* e) {
    setNA(); // No parameters needed
}

// Additional helper functions
extern "C" void getWarningsSet_C() {
    getWarningsSet();
}

extern "C" int getWarningSetEcuProtocol_C() {
    return warningSet.ecuProtocol;
}