//
//  cRoom.cpp
//  Gierka
//
//  Created by Kamil Majchrzak on 12/09/2024.
//

#include "Room.hpp"
#include "IObserver.h"
#include "ISubject.h"
#include <iostream>

using namespace std;

cRoom::cRoom() :randomized_color_(rand()%7),
                color_(&colors_[randomized_color_]),
                brick_amount_(8),
                brick_width_(10),
                brick_height_(10),
                angle_(0),
                is_rotating_(false)
{
    randomized_color_ = rand() % 7;
    door_[NORTH] = rand() % 2;
    door_[SOUTH] = rand() % 2;
    door_[EAST] = rand() % 2;
    door_[WEST] = rand() % 2;
    bricks_ = {{{1,1,door_[NORTH],door_[NORTH],door_[NORTH],door_[NORTH],1,1},
                       {1,0,0,0,0,0,0,1},
                       {door_[WEST],0,0,0,0,0,0,door_[EAST]},
                       {door_[WEST],0,0,0,0,0,0,door_[EAST]},
                       {door_[WEST],0,0,0,0,0,0,door_[EAST]},
                       {door_[WEST],0,0,0,0,0,0,door_[EAST]},
                       {1,0,0,0,0,0,0,1},
                       {1,1,door_[SOUTH],door_[SOUTH],door_[SOUTH],door_[SOUTH],1,1}}};
}

void cRoom::UpdateBricks()
{
    randomized_color_ = rand() % 7;
    door_[NORTH] = rand() % 2;
    door_[SOUTH] = rand() % 2;
    door_[EAST] = rand() % 2;
    door_[WEST] = rand() % 2;
    bricks_ = {{{1,1,door_[NORTH],door_[NORTH],door_[NORTH],door_[NORTH],1,1},
                {1,0,0,0,0,0,0,1},
                {door_[WEST],0,0,0,0,0,0,door_[EAST]},
                {door_[WEST],0,0,0,0,0,0,door_[EAST]},
                {door_[WEST],0,0,0,0,0,0,door_[EAST]},
                {door_[WEST],0,0,0,0,0,0,door_[EAST]},
                {1,0,0,0,0,0,0,1},
                {1,1,door_[SOUTH],door_[SOUTH],door_[SOUTH],door_[SOUTH],1,1}}};
}

void cRoom::Draw(float x_position, float y_position)
{
    // TODO: Make (not draw) bounding box accordingly (for collision?)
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
                              colors_[randomized_color_]);
            }
        }
    }
    rlPopMatrix();
}


int cRoom::GetLength()
{
    return this->brick_width_ * brick_amount_; //10px * 8 = 80px
}

Color * cRoom::GetColor() {
    return this->color_;
}

cRoom::~cRoom()
{

}

void cRoom::Update() {

    if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT) && !is_rotating_)
    {
        is_rotating_ = true;
        rots_num_++;
    }

    if (is_rotating_) {
        angle_ += 500 * GetFrameTime();
        if (angle_ >= rots_num_ * 90) {
            angle_ = rots_num_ * 90;
            is_rotating_ = false;
        }
    }

    if (IsMouseButtonPressed(MOUSE_BUTTON_RIGHT) && !is_rotating_)
    {
        UpdateBricks();
    }

}

void cRoom::UpdateObserver(ISubject *subject, EventType type) {

}
