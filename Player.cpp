#include "Player.hpp"

#include <list>
#include <raylib.h>
#include "raymath.h"
#include "rlgl.h"

// void Player::addObserver(IObserver *observer) {
//         mObservers.push_back(observer);
// }
//
// void Player::removeObserver(IObserver *observer) {
//         auto it = std::find(mObservers.begin(), mObservers.end(), observer);
//         if (it != mObservers.end()) {
//                 mObservers.erase(it);
//         }
// }
//
// void Player::notify() {
//         for (auto observer : mObservers) {
//                 observer->UpdateObserver();
//         }
// }


void Player::DrawPlayer() {
        HideCursor();
        DrawCircle(GetMousePosition().x,GetMousePosition().y,10,WHITE);
}

Vector2 Player::GetPosition() {
        position_ = GetMousePosition();
}
