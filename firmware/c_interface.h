#pragma once

#ifdef __cplusplus
extern "C" {
#endif

// C-compatible wrapper functions for UI event handlers
void setCanBusEnabled_C(void* e);
void setHaltechProtocol_C(void* e);
void setRusEFIProtocol_C(void* e);
void rpmWarnSetPlus_C(void* e);
void rpmWarnSetMinus_C(void* e);
void setTurbo_C(void* e);
void setNA_C(void* e);

// Additional C-compatible helper functions
void getWarningsSet_C();
void updateProtocolSelectionVisibility_C();
int getWarningSetCanBusEnabled_C();
int getWarningSetEcuProtocol_C();

#ifdef __cplusplus
}
#endif