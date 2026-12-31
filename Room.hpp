//
//  cRoom.hpp
//  Gierka
//
//  Created by Kamil Majchrzak on 12/09/2024.
//

#ifndef cRoom_hpp
#define cRoom_hpp

#include <array>
#include <map>
#include <list>
#include <vector>
#include <stdio.h>
#include <raylib.h>
#include <rlgl.h>
#include <raymath.h>

enum class RoomBonus {
    None = 0,
    Smiley = 1,
    X = 2
};

// Palette shared by rooms and players (selectable in OPTIONS).
inline const Color kRoomColorPalette[7] = {
    RED, BLUE, GREEN, YELLOW, ORANGE, PURPLE, WHITE
};

class cRoom
{
public:
    static constexpr float kStarRadius = 12.0f;
    static constexpr float kBonusRadius = 13.0f;
    cRoom();
    ~cRoom();
    void UpdateBricks();
    void Update();
    void TriggerRotation();
    void ResetRotation();
    void Configure(int colorIndex, int doorMask, bool hasStar);
    void Draw(float x_position, float y_position);
    int GetLength() const;
    Color* GetColor();
    int GetColorIndex() const;
    int GetBaseColorIndex() const;
    int GetDoorMask() const;
    int GetRotationSteps() const;
    int GetTotalRotationSteps() const;
    int GetColorOverride() const;
    bool IsRotating() const;
    bool HasStar() const;
    void SetHasStar(bool hasStar);
    RoomBonus GetBonus() const;
    void SetBonus(RoomBonus bonus);
    void SetDoorsOpenOverride(bool enabled);
    void SetColorOverride(int colorIndex);
    // Applies a state received from an online host (used by the client view).
    void SyncNetworkState(int baseColorIndex, int doorMask, bool hasStar, int totalRotationSteps,
                          RoomBonus bonus, bool doorsOpenOverride, int colorOverride);
    bool ResolveCollision(Vector2 &worldPosition, float worldRadius, Vector2 roomCenter, float worldScale) const;
private:
    void RebuildBricks();
    //TODO:
    // Clean it
    int brick_width_; //single brick width, not whole room!
    int brick_height_;
    int brick_amount_;
    float x_position_;
    float y_position_;
    float angle_;
    Color colors_[7] = {RED, BLUE, GREEN, YELLOW, ORANGE, PURPLE, WHITE};
    Color *color_;
    int randomized_color_;
    int rots_num_ = 0;
    bool is_rotating_;
    bool has_star_ = false;
    RoomBonus bonus_ = RoomBonus::None;
    bool doorsOpenOverride_ = false;
    int colorOverride_ = -1;
    enum DOOR {NORTH, SOUTH, EAST, WEST};
    std::map <DOOR, bool> door_;
    //Model room
    std::array < std::array<bool,8>,8> bricks_;
    //std::map<IObserver *, int> list_observer_; //cRoom and its color?
    //std::vector<IObserver*> mObservers;
};

#endif /* Room_hpp */
