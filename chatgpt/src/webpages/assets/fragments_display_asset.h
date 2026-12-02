#pragma once

#include <Arduino.h>

// Display tab body for /printer (only streamed when ENABLE_LCD_SCREEN==1).
// Controls + a text preview panel; the page draws the panel, the device keeps
// no bitmap. No page shell: it lives inside the tab panel.
extern const char PAGE_DISPLAY_SETTINGS[] PROGMEM;
