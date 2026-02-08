#include "c_interface.h"
#include "updaters.h"
#include "lvgl.h"

// C-compatible wrapper functions that call the actual C++ implementations

extern "C" void setCanBusEnabled_C(void* e) {
    setCanBusEnabled((lv_event_t*)e);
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

extern "C" void updateProtocolSelectionVisibility_C() {
    updateProtocolSelectionVisibility();
}

extern "C" int getWarningSetCanBusEnabled_C() {
    return warningSet.canBusEnabled ? 1 : 0;
}

extern "C" int getWarningSetEcuProtocol_C() {
    return warningSet.ecuProtocol;
}