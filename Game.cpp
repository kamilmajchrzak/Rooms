#include "Game.hpp"

//TODO:
//Make game create Grid as dense as the player might want ie. 4x4, 5x5, 10x10 etc.
//Make rotate rooms by a color, when the player is inside
cGame::cGame(int density, int screenWidth, int screenHeight, Player* player) : mScreenHeight(screenHeight),
                                                                                mScreenWidth(screenWidth)
{
    int gap = 10;
    this->density = density;
    totalWidth = this->mRoom.getLength() * density + this->mRoom.getLength() * density;
    totalHeight = this->mRoom.getLength() * density + this->mRoom.getLength() * density;
    mGrid.resize(density, std::vector<Position>(density));
    for (int c = 0; c < density; c++)
    {
        for (int r = 0; r < density; r++)
        {
            mPosition.x = ((mRoom.getLength()) * r) + (r * gap);
            mPosition.y = ((mRoom.getLength()) * c) + (c * gap);
            mGrid.at(c).at(r) = mPosition;
        }
    }
    //Populate grid with Rooms
    mRooms.resize(density, std::vector<cRoom>(density));
    // for (int c = 0; c < density; c++) {
    //     for (int r = 0; r < density; r++) {
    //         player->addObserver(&mRooms[c][r]);
    //     }
    // }
}

void cGame::Update() 
{
    rlPushMatrix();
    //TRS
    rlTranslatef(mScreenWidth/2, mScreenHeight/2,0);
    //rlRotatef()
    //rlScalef()
        rlPushMatrix();
        rlTranslatef(-totalWidth/2 + mRoom.getLength()/2, -totalHeight/2 + mRoom.getLength()/2,0); //TODO: This can't be left like this. But it does the job tho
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
    rlPopMatrix();
    // if (mPlayer->getPosition().x)
}

cGame::~cGame() 
{
    //std::cout<<"Game closed\n";
};