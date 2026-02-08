#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// C-compatible wrapper functions for UI event handlers
void setSpeeduinoProtocol_C(void* e);
void setHaltechProtocol_C(void* e);
void setRusEFIProtocol_C(void* e);
void rpmWarnSetPlus_C(void* e);
void rpmWarnSetMinus_C(void* e);
void cltWarnSetPlus_C(void* e);
void cltWarnSetMinus_C(void* e);
void iatWarnSetPlus_C(void* e);
void iatWarnSetMinus_C(void* e);
void oilTWarnSetPlus_C(void* e);
void oilTWarnSetMinus_C(void* e);
void oilPWarnSetPlus_C(void* e);
void oilPWarnSetMinus_C(void* e);
void fuelPWarnSetPlus_C(void* e);
void fuelPWarnSetMinus_C(void* e);
void vBattWarnSetPlus_C(void* e);
void vBattWarnSetMinus_C(void* e);
void setTurbo_C(void* e);
void setNA_C(void* e);

// Additional C-compatible helper functions
void getWarningsSet_C();
bool validateSettings_C(); // New validation function for C interface
void clearCorruptedPreferences(); // Clean corrupted preferences
int getWarningSetEcuProtocol_C();

// UI update control functions 
void stopAllUIUpdates();
void resumeUIUpdates();

#ifdef __cplusplus
}
#endif