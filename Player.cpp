#include "Player.hpp"
#include <raylib.h>
#include "raymath.h"
#include "rlgl.h"

void Player::drawPlayer() {
        HideCursor();
        DrawCircle(GetMousePosition().x,GetMousePosition().y,10,WHITE);
}

Vector2 Player::getPosition() {
        position = GetMousePosition();
}
