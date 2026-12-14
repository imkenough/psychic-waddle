/**
 * @file StatusScreen.h
 * @brief Status/info screen
 */

#pragma once

#include "UIScreen.h"

class StatusScreen : public UIScreen {
public:
    StatusScreen(TFT_eSPI* tft);
    
    void init() override;
    void draw(uint32_t now, const PositionData& position, bool forceFullRedraw) override;
    void onEnter() override;
    
private:
    uint32_t lastHeapLog = 0;
    uint32_t lastDrawTime = 0;
};