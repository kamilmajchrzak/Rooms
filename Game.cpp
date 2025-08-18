#include "Game.hpp"

//TODO:
//Make game create Grid as dense as the player might want ie. 4x4, 5x5, 10x10 etc.
//Make rotate rooms by a color, when the player is inside
cGame::cGame(int density, int screenWidth, int screenHeight) : mscreenHeight(screenHeight),
                                                                mscreenWidth(screenWidth)
{
    this->density = density;
    totalWidth = this->mRoom.getLength() * density + this->mRoom.getLength() * density;
    totalHeight = this->mRoom.getLength() * density + this->mRoom.getLength() * density;
    mGrid.resize(density, std::vector<Position>(density));
    for (int c = 0; c < density; c++)
    {
        for (int r = 0; r < density; r++)
        {
            mPosition.x = ((mRoom.getLength()) * r) + (r * 10);
            mPosition.y = ((mRoom.getLength()) * c) + (c * 10);
            mGrid.at(c).at(r) = mPosition;
        }
    }
    //Populate grid with Rooms
    mRooms.resize(density, std::vector<cRoom>(density));
}

void cGame::Update() 
{
    rlPushMatrix();
    //TRS
    rlTranslatef(mscreenWidth/2, 200,0);
    //rlRotatef()
    //rlScalef()
    for (int c = 0; c < density; c++)
    {
        for (int r = 0; r < density; r++)
        {
            mRooms.at(c).at(r).Update();
            mRooms.at(c).at(r).Draw(mGrid.at(c).at(r).x + (r * mRoom.getLength()),
                                   mGrid.at(c).at(r).y + (c * mRoom.getLength()));
        }
    }
    rlPopMatrix();
}

cGame::~cGame() 
{
    //std::cout<<"Game closed\n";
};