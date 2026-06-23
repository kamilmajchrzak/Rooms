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
#include "IObserver.h"
#include "ISubject.h"

class cRoom : public IObserver
{
public:
    cRoom();
    ~cRoom();
    void UpdateBricks();
    void Update();
    void UpdateObserver(ISubject *subject, EventType type) override;
    void Draw(float x_position, float y_position);
    int GetLength();
    Color* GetColor();
private:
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
    enum DOOR {NORTH, SOUTH, EAST, WEST};
    std::map <DOOR, bool> door_;
    //Model room
    std::array < std::array<bool,8>,8> bricks_;
    //std::map<IObserver *, int> list_observer_; //cRoom and its color?
    //std::vector<IObserver*> mObservers;
};

#endif /* Room_hpp */
