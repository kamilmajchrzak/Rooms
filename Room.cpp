//
//  cRoom.cpp
//  Gierka
//
//  Created by Kamil Majchrzak on 12/09/2024.
//

#include "Room.hpp"
#include <cmath>
#include <iostream>

using namespace std;

cRoom::cRoom() :randomized_color_(rand()%7),
                color_(nullptr),
                brick_amount_(8),
                brick_width_(10),
                brick_height_(10),
                angle_(0),
                is_rotating_(false)
{
    color_ = &colors_[randomized_color_];
    door_[NORTH] = rand() % 2;
    door_[SOUTH] = rand() % 2;
    door_[EAST] = rand() % 2;
    door_[WEST] = rand() % 2;
    RebuildBricks();
}

void cRoom::RebuildBricks()
{
    // door_[SIDE] == true means an OPEN passage; false means a solid wall.
    // In the brick matrix 1 = solid wall brick, 0 = empty space.
    // During the ":)" bonus all doors are forced open.
    const bool northWall = !(doorsOpenOverride_ || door_[NORTH]);
    const bool southWall = !(doorsOpenOverride_ || door_[SOUTH]);
    const bool eastWall  = !(doorsOpenOverride_ || door_[EAST]);
    const bool westWall  = !(doorsOpenOverride_ || door_[WEST]);
    bricks_ = {{{1,1,northWall,northWall,northWall,northWall,1,1},
                {1,0,0,0,0,0,0,1},
                {westWall,0,0,0,0,0,0,eastWall},
                {westWall,0,0,0,0,0,0,eastWall},
                {westWall,0,0,0,0,0,0,eastWall},
                {westWall,0,0,0,0,0,0,eastWall},
                {1,0,0,0,0,0,0,1},
                {1,1,southWall,southWall,southWall,southWall,1,1}}};
}

void cRoom::UpdateBricks()
{
    randomized_color_ = rand() % 7;
    color_ = &colors_[randomized_color_];
    door_[NORTH] = rand() % 2;
    door_[SOUTH] = rand() % 2;
    door_[EAST] = rand() % 2;
    door_[WEST] = rand() % 2;
    RebuildBricks();
}

void cRoom::Draw(float x_position, float y_position)
{
    rlPushMatrix();
    //TRS
    rlTranslatef(x_position,y_position,0);
    rlRotatef(angle_, 0, 0, 1);
    rlScalef(2,2,0);
    for (int r = 0; r <= 7; r++)
    {    for (int c = 0; c <= 7; c++)
        {
            if (bricks_[c][r] == true)
            {
                //Each brick * its size - position of internal matrix
                //so it can be moved by its center, not 0,0 from top
                DrawRectangle(((r * 10) - brick_width_ * bricks_[0].size()/2),
                              ((c * 10) - brick_height_ * bricks_[0].size()/2),
                              brick_width_,
                              brick_height_,
                              colors_[GetColorIndex()]);
            }
        }
    }

    if (has_star_)
    {
        // Draw a simple 5-pointed star at the room center.
        const int points = 5;
        const float outer = kStarRadius;
        const float inner = kStarRadius * 0.45f;
        Vector2 vertices[points * 2];
        for (int i = 0; i < points * 2; i++)
        {
            const float radius = (i % 2 == 0) ? outer : inner;
            const float a = (-PI / 2.0f) + (i * PI / points);
            vertices[i] = { cosf(a) * radius, sinf(a) * radius };
        }
        for (int i = 0; i < points * 2; i++)
        {
            const Vector2 &a = vertices[i];
            const Vector2 &b = vertices[(i + 1) % (points * 2)];
            DrawTriangle({0, 0}, a, b, GOLD);
            DrawTriangle({0, 0}, b, a, GOLD);
        }
    }

    rlPopMatrix();

    // Bonus icons stay upright: they are drawn at the room center without the
    // room's rotation transform, so they do not spin together with the room.
    if (bonus_ != RoomBonus::None)
    {
        rlPushMatrix();
        rlTranslatef(x_position, y_position, 0);
        rlScalef(2, 2, 0);

        if (bonus_ == RoomBonus::Smiley)
        {
            const Color faceColor = { 255, 215, 40, 255 };
            DrawCircle(0, 0, kBonusRadius, faceColor);
            DrawCircleLines(0, 0, kBonusRadius, BLACK);
            DrawCircle(-5, -4, 2.2f, BLACK);
            DrawCircle(5, -4, 2.2f, BLACK);
            DrawRing({ 0, 2 }, 6.5f, 8.5f, 20.0f, 160.0f, 16, BLACK);
        }
        else if (bonus_ == RoomBonus::X)
        {
            const Color xColor = { 255, 70, 200, 255 };
            DrawLineEx({ -9, -9 }, { 9, 9 }, 5.0f, xColor);
            DrawLineEx({ -9, 9 }, { 9, -9 }, 5.0f, xColor);
        }

        rlPopMatrix();
    }
}

int cRoom::GetLength() const
{
    return this->brick_width_ * brick_amount_; //10px * 8 = 80px
}

Color * cRoom::GetColor() {
    return &this->colors_[GetColorIndex()];
}

int cRoom::GetColorIndex() const {
    return (colorOverride_ >= 0) ? colorOverride_ : randomized_color_;
}

int cRoom::GetBaseColorIndex() const {
    return randomized_color_;
}

int cRoom::GetDoorMask() const {
    int mask = 0;
    if (door_.at(NORTH)) mask |= (1 << 0); // N
    if (door_.at(EAST))  mask |= (1 << 1); // E
    if (door_.at(SOUTH)) mask |= (1 << 2); // S
    if (door_.at(WEST))  mask |= (1 << 3); // W
    return mask;
}

int cRoom::GetRotationSteps() const {
    return ((rots_num_ % 4) + 4) % 4;
}

int cRoom::GetTotalRotationSteps() const {
    return rots_num_;
}

int cRoom::GetColorOverride() const {
    return colorOverride_;
}

void cRoom::SyncNetworkState(int baseColorIndex, int doorMask, bool hasStar, int totalRotationSteps,
                             RoomBonus bonus, bool doorsOpenOverride, int colorOverride)
{
    baseColorIndex = ((baseColorIndex % 7) + 7) % 7;
    bool rebuild = false;

    if (randomized_color_ != baseColorIndex)
    {
        randomized_color_ = baseColorIndex;
        color_ = &colors_[randomized_color_];
    }

    doorMask &= 0xF;
    if (GetDoorMask() != doorMask)
    {
        door_[NORTH] = (doorMask & (1 << 0)) != 0;
        door_[EAST]  = (doorMask & (1 << 1)) != 0;
        door_[SOUTH] = (doorMask & (1 << 2)) != 0;
        door_[WEST]  = (doorMask & (1 << 3)) != 0;
        rebuild = true;
    }

    has_star_ = hasStar;
    if (doorsOpenOverride_ != doorsOpenOverride)
    {
        doorsOpenOverride_ = doorsOpenOverride;
        rebuild = true;
    }
    if (rebuild)
    {
        RebuildBricks();
    }

    colorOverride_ = colorOverride;
    bonus_ = bonus;

    const int targetTurns = totalRotationSteps;
    const int targetSteps = ((targetTurns % 4) + 4) % 4;
    if (targetTurns < rots_num_)
    {
        // A reset/new level: snap to the new rotation state immediately
        // instead of unwinding through the board.
        rots_num_ = targetTurns;
        angle_ = targetSteps * 90.0f;
        is_rotating_ = false;
    }
    else if (targetTurns > rots_num_)
    {
        // Host rotation progress only ever increases; animate forward to it.
        rots_num_ = targetTurns;
        is_rotating_ = true;
    }
}

bool cRoom::IsRotating() const {
    return is_rotating_;
}

bool cRoom::HasStar() const {
    return has_star_;
}

void cRoom::SetHasStar(bool hasStar) {
    has_star_ = hasStar;
}

RoomBonus cRoom::GetBonus() const {
    return bonus_;
}

void cRoom::SetBonus(RoomBonus bonus) {
    bonus_ = bonus;
}

void cRoom::SetDoorsOpenOverride(bool enabled) {
    if (doorsOpenOverride_ == enabled) return;
    doorsOpenOverride_ = enabled;
    RebuildBricks();
}

void cRoom::SetColorOverride(int colorIndex) {
    colorOverride_ = colorIndex;
}

void cRoom::ResetRotation() {
    angle_ = 0;
    rots_num_ = 0;
    is_rotating_ = false;
}

void cRoom::Configure(int colorIndex, int doorMask, bool hasStar) {
    randomized_color_ = ((colorIndex % 7) + 7) % 7;
    color_ = &colors_[randomized_color_];
    door_[NORTH] = (doorMask & (1 << 0)) != 0;
    door_[EAST]  = (doorMask & (1 << 1)) != 0;
    door_[SOUTH] = (doorMask & (1 << 2)) != 0;
    door_[WEST]  = (doorMask & (1 << 3)) != 0;
    doorsOpenOverride_ = false;
    colorOverride_ = -1;
    RebuildBricks();
    has_star_ = hasStar;
    bonus_ = RoomBonus::None;
    ResetRotation();
}

bool cRoom::ResolveCollision(Vector2 &worldPosition, float worldRadius, Vector2 roomCenter, float worldScale) const
{
    const float angleRad = angle_ * DEG2RAD;

    // Transform the player's circle into the room's local (unscaled) brick space.
    Vector2 relative = { worldPosition.x - roomCenter.x, worldPosition.y - roomCenter.y };
    Vector2 local = Vector2Rotate(relative, -angleRad);
    local.x /= worldScale;
    local.y /= worldScale;
    const float localRadius = worldRadius / worldScale;

    bool collided = false;
    const int size = static_cast<int>(bricks_.size());
    for (int c = 0; c < size; c++)
    {
        for (int r = 0; r < size; r++)
        {
            if (!bricks_[c][r]) continue;

            const float rectX = (r * brick_width_) - (brick_width_ * size / 2.0f);
            const float rectY = (c * brick_height_) - (brick_height_ * size / 2.0f);
            const float rectW = brick_width_;
            const float rectH = brick_height_;

            const float closestX = Clamp(local.x, rectX, rectX + rectW);
            const float closestY = Clamp(local.y, rectY, rectY + rectH);
            const Vector2 diff = { local.x - closestX, local.y - closestY };
            const float distSq = diff.x * diff.x + diff.y * diff.y;

            if (distSq < localRadius * localRadius)
            {
                collided = true;
                if (distSq > 0.000001f)
                {
                    const float dist = sqrtf(distSq);
                    const float penetration = localRadius - dist;
                    local.x += (diff.x / dist) * penetration;
                    local.y += (diff.y / dist) * penetration;
                }
                else
                {
                    // Circle center is inside the brick: push out via the nearest edge.
                    const float left = local.x - rectX;
                    const float right = (rectX + rectW) - local.x;
                    const float top = local.y - rectY;
                    const float bottom = (rectY + rectH) - local.y;
                    const float minDist = fminf(fminf(left, right), fminf(top, bottom));
                    if (minDist == left) local.x = rectX - localRadius;
                    else if (minDist == right) local.x = rectX + rectW + localRadius;
                    else if (minDist == top) local.y = rectY - localRadius;
                    else local.y = rectY + rectH + localRadius;
                }
            }
        }
    }

    if (collided)
    {
        local.x *= worldScale;
        local.y *= worldScale;
        const Vector2 rotated = Vector2Rotate(local, angleRad);
        worldPosition.x = roomCenter.x + rotated.x;
        worldPosition.y = roomCenter.y + rotated.y;
    }
    return collided;
}

cRoom::~cRoom()
{

}

void cRoom::TriggerRotation() {
    if (!is_rotating_) {
        is_rotating_ = true;
        rots_num_++;
    }
}

void cRoom::Update() {
    // Animate rotation when triggered (by Game based on player/color rules)
    if (is_rotating_) {
        angle_ += 500 * GetFrameTime();
        if (angle_ >= rots_num_ * 90) {
            angle_ = rots_num_ * 90;
            is_rotating_ = false;
        }
    }
}