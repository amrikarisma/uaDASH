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

extern "C" bool validateSettings_C() {
    // Safe validation check for C interface without recursion
    bool isValid = true;
    
    // Add null safety check for preferences
    static bool preferencesValid = true;
    if (!preferencesValid) {
        // If preferences are corrupted, use safe defaults without touching flash
        warningSet.rpm = DEF_WARN_RPM;
        warningSet.iat = DEF_WARN_IAT;
        warningSet.clt = DEF_WARN_CLT;
        warningSet.oilTemp = DEF_WARN_OIL_T;
        warningSet.oilPress = DEF_WARN_OIL_P;
        warningSet.fuelPress = DEF_WARN_FUEL_P;
        warningSet.vBatt = DEF_WARN_VBATT;
        warningSet.isTurbo = DEF_IS_TURBO;
        warningSet.ecuProtocol = DEF_ECU_PROTOCOL;
        return false;
    }
    
    // Check for completely invalid/corrupted values that could cause crashes
    if (warningSet.rpm < 0 || warningSet.rpm > 99999 ||
        warningSet.clt < -100 || warningSet.clt > 300 ||
        warningSet.iat < -100 || warningSet.iat > 300 ||
        warningSet.vBatt < 0.0 || warningSet.vBatt > 50.0 ||
        warningSet.ecuProtocol < 0 || warningSet.ecuProtocol > 10) {
        
        // Force safe default values immediately without accessing preferences
        warningSet.rpm = DEF_WARN_RPM;
        warningSet.iat = DEF_WARN_IAT;
        warningSet.clt = DEF_WARN_CLT;
        warningSet.oilTemp = DEF_WARN_OIL_T;
        warningSet.oilPress = DEF_WARN_OIL_P;
        warningSet.fuelPress = DEF_WARN_FUEL_P;
        warningSet.vBatt = DEF_WARN_VBATT;
        warningSet.isTurbo = DEF_IS_TURBO;
        warningSet.ecuProtocol = DEF_ECU_PROTOCOL;
        
        // Mark preferences as possibly invalid to avoid flash access
        preferencesValid = false;
        isValid = false;
    }
    
    return isValid;
}

extern "C" void clearCorruptedPreferences() {
    // Safely clear corrupted preferences
    if (preferences.begin("warn", false)) {
        preferences.clear();
        preferences.end();
        
        // Save default values
        if (preferences.begin("warn", false)) {
            preferences.putInt("rpm", DEF_WARN_RPM);
            preferences.putInt("iat", DEF_WARN_IAT);
            preferences.putInt("clt", DEF_WARN_CLT);
            preferences.putInt("oilT", DEF_WARN_OIL_T);
            preferences.putInt("oilP", DEF_WARN_OIL_P);
            preferences.putInt("fuelP", DEF_WARN_FUEL_P);
            preferences.putFloat("vBatt", DEF_WARN_VBATT);
            preferences.putBool("turbo", DEF_IS_TURBO);
            preferences.putInt("ecuProto", DEF_ECU_PROTOCOL);
            preferences.end();
        }
    }
}

extern "C" int getWarningSetEcuProtocol_C() {
    return warningSet.ecuProtocol;
}