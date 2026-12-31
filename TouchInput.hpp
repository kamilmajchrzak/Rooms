#ifndef ROOMS_TOUCH_INPUT_HPP
#define ROOMS_TOUCH_INPUT_HPP

#include <raylib.h>

// Touch input helper. On desktop builds touch input is simply inactive; on the
// web build it tracks a single finger on the game canvas, detecting quick
// swipe flicks (one discrete move in a cardinal direction) and taps (rotate).
namespace touchinput {

struct State {
    bool active = false;
    int id = -1;
    int downSerial = 0;
    int tapSerial = 0;
    int swipeSerial = 0;
    int swipeDirX = 0;
    int swipeDirY = 0;
    float deltaCssX = 0.0f;
    float deltaCssY = 0.0f;
    float moveCss = 0.0f;
    Vector2 start = { 0.0f, 0.0f };
    Vector2 current = { 0.0f, 0.0f };
};

// Installs the browser listeners (web only). Call once after InitWindow().
void Initialize();

// Mobile / touch-first browser layout (larger UI, mobile menus).
bool IsMobileLayout();

// True when the latest input should use touch gesture semantics rather than
// desktop cursor-following mouse semantics.
bool IsTouchMode();

// Reads the current touch gesture state for this frame.
State ReadState();

// Called when a new game/round starts so a tap that pressed a menu button does
// not immediately rotate a room in the freshly spawned level.
void ResetForNewGame();

} // namespace touchinput

#endif // ROOMS_TOUCH_INPUT_HPP
