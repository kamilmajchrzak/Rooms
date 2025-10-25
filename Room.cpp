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

cRoom::cRoom() :mRandomizedColor(rand()%7),
                mWidth(10),
                mHeight(10),
                mAngle(0),
                isRotating(false)
{
    mRandomizedColor = rand() % 7;
    pDoor[NORTH] = rand() % 2;
    pDoor[SOUTH] = rand() % 2;
    pDoor[EAST] = rand() % 2;
    pDoor[WEST] = rand() % 2;
    mBricks = {{{1,1,pDoor[NORTH],pDoor[NORTH],pDoor[NORTH],pDoor[NORTH],1,1},
                       {1,0,0,0,0,0,0,1},
                       {pDoor[WEST],0,0,0,0,0,0,pDoor[EAST]},
                       {pDoor[WEST],0,0,0,0,0,0,pDoor[EAST]},
                       {pDoor[WEST],0,0,0,0,0,0,pDoor[EAST]},
                       {pDoor[WEST],0,0,0,0,0,0,pDoor[EAST]},
                       {1,0,0,0,0,0,0,1},
                       {1,1,pDoor[SOUTH],pDoor[SOUTH],pDoor[SOUTH],pDoor[SOUTH],1,1}}};
}

void cRoom::UpdateBricks()
{
    mRandomizedColor = rand() % 7;
    pDoor[NORTH] = rand() % 2;
    pDoor[SOUTH] = rand() % 2;
    pDoor[EAST] = rand() % 2;
    pDoor[WEST] = rand() % 2;
    mBricks = {{{1,1,pDoor[NORTH],pDoor[NORTH],pDoor[NORTH],pDoor[NORTH],1,1},
                {1,0,0,0,0,0,0,1},
                {pDoor[WEST],0,0,0,0,0,0,pDoor[EAST]},
                {pDoor[WEST],0,0,0,0,0,0,pDoor[EAST]},
                {pDoor[WEST],0,0,0,0,0,0,pDoor[EAST]},
                {pDoor[WEST],0,0,0,0,0,0,pDoor[EAST]},
                {1,0,0,0,0,0,0,1},
                {1,1,pDoor[SOUTH],pDoor[SOUTH],pDoor[SOUTH],pDoor[SOUTH],1,1}}};
}

void cRoom::Draw(float mXPos, float mYPos)
{
    // Make (not draw) bounding box accordingly (for collision?)
    rlPushMatrix();
    //TRS
    rlTranslatef(mXPos,mYPos,0); 
    rlRotatef(mAngle, 0, 0, 1);
    rlScalef(2,2,0);
    for (int r = 0; r <= 7; r++)
    {    for (int c = 0; c <= 7; c++)
        {
            if (mBricks[c][r] == true)
            {
                //Each brick * its size - position of internal matrix
                //so it can be moved by its center, not 0,0 from top
                DrawRectangle(((r * 10) - mWidth * mBricks[0].size()/2), 
                              ((c * 10) - mHeight * mBricks.size()/2), 
                              mWidth, 
                              mHeight, 
                              mColor[mRandomizedColor]);
            }
        }
    }
    rlPopMatrix();
}

void cRoom::drawCross(float X, float Y)
{
    DrawLine(-10,0,10,0,WHITE);
    DrawLine(0,-10,0,10,WHITE);
}

int cRoom::getLength()
{
    return this->mWidth * mBricks[0].size(); //10px * 8 = 80px
}

// void cRoom::addObserver(IObserver *observer) {
//     mObservers.push_back(observer);
// }

// void cRoom::removeObserver(IObserver *observer) {
//     mObservers.erase(std::remove(mObservers.begin(), mObservers.end(), observer));
// }

// void cRoom::UpdateObserver(ISubject *subject) {
//     if () {
//         //this(color)->rotate();
//     }
// }

// void cRoom::notify() {
//     for (auto observer : mObservers) {
//
//     }
// }


cRoom::~cRoom()
{

}

void cRoom::Update() {

    if (IsKeyPressed(KEY_SPACE) && !isRotating)
    {
        isRotating = true;
        rots_num++;
    }

    if (isRotating) {
        mAngle += 500 * GetFrameTime();
        if (mAngle >= rots_num * 90) {
            mAngle = rots_num * 90;
            isRotating = false;
        }
    }

    if (IsKeyPressed(KEY_R) && !isRotating)
    {
        UpdateBricks();
    }

}
