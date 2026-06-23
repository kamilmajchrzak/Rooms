#ifndef __GAME_HPP__
#define __GAME_HPP__

#include <vector>
#include <map>
#include <raylib.h>
#include "Room.hpp"
#include "Player.hpp"

class Game
{
    private:
        cRoom room_;
        int density_;
        int gap_;
        int screen_height_, screen_width_;
        int all_rooms_width_, all_rooms_height_;
        Vector2 world_center_;
        std::string debug_string_;
        Vector2 position_;
        std::vector<std::vector<Vector2>> grid_;
        std::vector<std::vector<cRoom>> vrooms_;
        Player *player_;
    public:
        Game();
        Game(int density, int screenWidth, int screenHeight, Player *player);
        ~Game();
        void Update();
};

//Helpers
void DrawCross(float x_position, float y_position);

#endif
