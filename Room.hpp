//
//  cRoom.hpp
//  Gierka
//
//  Created by Kamil Majchrzak on 12/09/2024.
//

#ifndef cRoom_hpp
#define cRoom_hpp

#include <stdio.h>
#include <raylib.h>
#include <rlgl.h>
#include <raymath.h>
#include <array>
#include <map>
#include <list>
#include <vector>
#include "IObserver.h"
#include "ISubject.h"

class cRoom
{
public:
    cRoom();
    ~cRoom();
    void UpdateBricks();
    void Update();
    void Draw(float mXPos, float mYPos);
    void drawCross(float X, float Y);
    int getLength();
    //Subject methods
    //void addObserver(IObserver *observer) override;
    //void removeObserver(IObserver *observer) override;
    //void notify() override; //Subject's method
    //Observer methods
    //void UpdateObserver(ISubject* subject) override;
private:
    //TODO:
    // Clean it
    int mWidth; //single brick width, not whole room!
    int mHeight;
    float mXPos;
    float mYPos;
    float mAngle;
    Color mColor[7] = {RED, BLUE, GREEN, YELLOW, ORANGE, PURPLE, WHITE};
    int mRandomizedColor;
    int rots_num = 0;
    bool isRotating;
    enum DOOR {NORTH, SOUTH, EAST, WEST};
    std::map <DOOR, bool> pDoor;
    //Model room
    std::array < std::array<bool,8>,8> mBricks;
    //std::map<IObserver *, int> list_observer_; //cRoom and its color?
    std::vector<IObserver*> mObservers;
};

#endif /* Room_hpp */
