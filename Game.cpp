#include "Game.hpp"

#include <cmath>
#include <iostream>
#include <ostream>
#include <string>

using namespace std;
//TODO:
//Make game create Grid as dense as the player might want ie. 4x4, 5x5, 10x10 etc.
//Make rotate rooms by a color, when the player is inside
Game::Game(int density, int screenWidth, int screenHeight, Player* player) : screen_height_(screenHeight),
                                                                                screen_width_(screenWidth),
                                                                                density_(density),
                                                                                gap_(10)
{
    world_center_.x = (screenWidth / 2);
    world_center_.y = (screenHeight / 2);
    all_rooms_width_ = (this->room_.GetLength() * density_) + (gap_ * density_) - gap_; //We don't want the last gap as the total length
    all_rooms_height_ = (this->room_.GetLength() * density_) + (gap_ * density_) - gap_;
    grid_.resize(density, std::vector<Vector2>(density));

    for (int c = 0; c < density; c++)
    {
        for (int r = 0; r < density; r++)
        {
            position_.x = ((room_.GetLength()) * r) + (r * gap_);
            position_.y = ((room_.GetLength()) * c) + (c * gap_);
            grid_.at(c).at(r) = position_;
        }
    }
    //Populate grid with Rooms
    vrooms_.resize(density, std::vector<cRoom>(density));
    // for (int c = 0; c < density; c++) {
    //     for (int r = 0; r < density; r++) {
    //         player->addObserver(&mRooms[c][r]);
    //     }
    // }
}

void Game::Update()
{
    rlPushMatrix();
    //TRS
    rlTranslatef(world_center_.x, world_center_.y,0); //Tu rysuję nową macierz na środku okna/ekranu!
    #ifndef NDEBUG
        DrawCircle(world_center_.x, world_center_.y, 50, WHITE);
        DrawCross(world_center_.x, world_center_.y);
    #endif
    //rlRotatef();
    //rlScalef(screen_height_/all_rooms_height_, screen_height_/all_rooms_width_, 0);
        rlPushMatrix();
        rlTranslatef(-(all_rooms_width_/2), -(all_rooms_height_/2),0); //TODO: This can't be left like this. But it does the job tho
        for (int c = 0; c < density_; c++)
            {
                for (int r = 0; r < density_; r++)
                {
                    vrooms_.at(c).at(r).Update(); //! To be changed!
                    rlPushMatrix();
                    //rlTranslatef(); //I know density_ and screen_height_. Room occupies one nth of the whole length.
                    vrooms_.at(c).at(r).Draw(grid_.at(c).at(r).x + (r * room_.GetLength()),
                                            grid_.at(c).at(r).y + (c * room_.GetLength()));
                    rlPopMatrix();
                    //DEBUG
                    #ifndef NDEBUG
                        debug_string_ = "x: " + to_string(grid_.at(c).at(r).x) + "\n" + "y: " + to_string(grid_.at(c).at(r).y) + "\n";
                    #endif
                    DrawText(debug_string_.c_str(),
                            grid_.at(c).at(r).x + (r * room_.GetLength()),
                            grid_.at(c).at(r).y + (c * room_.GetLength()),
                                20, WHITE);
                    // /DEBUG

                }
            }
        rlPopMatrix();
    rlPopMatrix();
    /*
    int col = static_cast<int>(std::floor(player_->GetPosition().x / vrooms_.at(0).at(0).GetLength()));
    int row = static_cast<int>(std::floor(player_->GetPosition().y / vrooms_.at(0).at(0).GetLength()));
    */
    //TODO:
    //Make position checker floor(player_positoon_/room_position_) -> respecting x and y origin!

    if (density_ >= 2) {
        if (IsKeyPressed(KEY_D)) {
            density_++;
            vrooms_.resize(density_, std::vector<cRoom>(density_));
            grid_.resize(density_, std::vector<Vector2>(density_));


        }
        if (IsKeyPressed(KEY_F)) {
            density_--;
            vrooms_.resize(density_);
            grid_.resize(density_);
        }
    }

}

Game::~Game()
{
    //std::cout<<"Game closed\n";
};


void DrawCross(float x_position, float y_position)
{
    DrawLine(-10,0,10,0,WHITE);
    DrawLine(0,-10,0,10,WHITE);
}
