#include "Game.hpp"

//TODO:
//Make game create Grid as dense as the player might want ie. 4x4, 5x5, 10x10 etc.
//Make rotate rooms by a color, when the player is inside
Game::Game(int density_, int screenWidth, int screenHeight, Player* player) : screen_height_(screenHeight),
                                                                                screen_width_(screenWidth)
{
    int gap = 10;
    this->density_ = density_;
    total_width_ = this->room_.GetLength() * density_ + this->room_.GetLength() * density_;
    total_height_ = this->room_.GetLength() * density_ + this->room_.GetLength() * density_;
    grid_.resize(density_, std::vector<position_>(density_));
    for (int c = 0; c < density_; c++)
    {
        for (int r = 0; r < density_; r++)
        {
            mPosition.x_ = ((room_.GetLength()) * r) + (r * gap);
            mPosition.y_ = ((room_.GetLength()) * c) + (c * gap);
            grid_.at(c).at(r) = mPosition;
        }
    }
    //Populate grid with Rooms
    vrooms_.resize(density_, std::vector<cRoom>(density_));
    // for (int c = 0; c < density_; c++) {
    //     for (int r = 0; r < density_; r++) {
    //         player->addObserver(&mRooms[c][r]);
    //     }
    // }
}

void Game::Update()
{
    rlPushMatrix();
    //TRS
    rlTranslatef(screen_width_/2, screen_height_/2,0);
    //rlRotatef()
    //rlScalef()
        rlPushMatrix();
        rlTranslatef(-total_width_/2 + room_.GetLength()/2, -total_height_/2 + room_.GetLength()/2,0); //TODO: This can't be left like this. But it does the job tho
        for (int c = 0; c < density_; c++)
        {
            for (int r = 0; r < density_; r++)
            {
                vrooms_.at(c).at(r).Update();
                vrooms_.at(c).at(r).Draw(grid_.at(c).at(r).x_ + (r * room_.GetLength()),
                                       grid_.at(c).at(r).y_ + (c * room_.GetLength()));

                // if (mPlayer->getPosition().x >= mGrid.at(c).at(r).x && mPlayer->getPosition().x >= mGrid.at(c).at(r).x &&
                //     (mPlayer->getPosition().y >= (mGrid.at(c).at(r).y + mRoom.getLength()) && mPlayer->getPosition().y >= (mGrid.at(c).at(r).y + mRoom.getLength()))) {
                //     //Checking whether im in a particular room lol
                // }
            }
        }
        rlPopMatrix();
    rlPopMatrix();

}

Game::~Game()
{
    //std::cout<<"Game closed\n";
};