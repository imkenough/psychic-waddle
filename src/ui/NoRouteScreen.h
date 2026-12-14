/**
 * @file NoRouteScreen.h
 * @brief Screen shown when no route is loaded
 */

#pragma once

#include "UIScreen.h"

class NoRouteScreen : public UIScreen {
public:
    NoRouteScreen(TFT_eSPI* tft);
    
    void init() override;
    void draw(uint32_t now, const PositionData& position, bool forceFullRedraw) override;
    void onEnter() override;
};