#ifndef DISPLAY_CONFIG_H
#define DISPLAY_CONFIG_H

#ifndef DEBUG
#define DEBUG
#endif

// Display Hardware Configuration (can be overridden by build flags)
// #define JC8048W550C             // JC8048W550C 5inch C-touch
#ifndef WAVESHARE_S3_LCD7
#ifndef WAVESHARE_S3_LCD7B
#ifndef WAVESHARE_S3_LCD5
#ifndef Sunton_S3_LCD7
#define WAVESHARE_S3_LCD7       // Default: Waveshare:ESP32-S3-Touch-LCD-7 800x480
#endif
#endif
#endif
#endif
// #define WAVESHARE_S3_LCD7B      // Waveshare:ESP32-S3-Touch-LCD-7B 1024x600
// #define WAVESHARE_S3_LCD5       // Waveshare:ESP32-S3-Touch-LCD-5 800x480
// #define Sunton_S3_LCD7          // Sunton_S3_LCD7 

// ECU Communication Configuration
// All ECU types are enabled for runtime selection
// ECU selection is now controlled via UI settings
#define ECU_RUSEFI              // RusEFI ECU via CAN bus
#define ECU_SPEEDUINO           // Speeduino ECU via Serial
#define ECU_HALTECH             // Haltech ECU via CAN bus

// Speeduino Serial Communication Pins
// GPIO17/18 are used by Waveshare LCD display, so use alternative pins
#ifdef ECU_SPEEDUINO
  #if defined(WAVESHARE_S3_LCD7) || defined(WAVESHARE_S3_LCD7B) || defined(WAVESHARE_S3_LCD5)
    #define SPEEDUINO_SERIAL_RX_PIN   44    // GPIO44 - RX pin for Speeduino
    #define SPEEDUINO_SERIAL_TX_PIN   43    // GPIO43 - TX pin for Speeduino
  #else
    // For other boards, GPIO17/18 might be available
    #define SPEEDUINO_SERIAL_RX_PIN   17    // GPIO17 - RX pin for Speeduino  
    #define SPEEDUINO_SERIAL_TX_PIN   18    // GPIO18 - TX pin for Speeduino
  #endif
#endif

// Display Resolution Configuration
#ifdef WAVESHARE_S3_LCD7
#define DISPLAY_800_480
#endif

#ifdef WAVESHARE_S3_LCD7B
#define DISPLAY_1024_600
#endif

#ifdef WAVESHARE_S3_LCD5
#define DISPLAY_800_480
#endif

#ifdef Sunton_S3_LCD7
#define DISPLAY_800_480
#endif

#ifdef JC8048W550C
#define DISPLAY_800_480
#endif


#endif  // HEADER