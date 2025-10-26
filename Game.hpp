#ifndef __GAME_HPP__
#define __GAME_HPP__

#include <raylib.h>
#include "Room.hpp"
#include "Player.hpp"
#include <vector>
#include <map>

class Game
{
    private:
        int density_;
        cRoom room_;
        int screen_height_;
        int screen_width_;
        int total_width_, total_height_;
        struct position_
            {
                int x_;
                int y_;
            } mPosition;
        std::vector<std::vector<position_>> grid_;
        std::vector<std::vector<cRoom>> vrooms_;
        std::map<Color, std::vector<std::vector<cRoom>>> mrooms_;
        Player *player_;
    public:
        Game();
        Game(int density, int screenWidth, int screenHeight, Player *player);
        ~Game();
        void Update();
};

#endif