#ifndef __GAME_HPP__
#define __GAME_HPP__

#include <raylib.h>
#include "Room.hpp"
#include "Player.hpp"
#include <vector>
class cGame
{
    private:
        int density;
        cRoom mRoom;
        int mScreenHeight;
        int mScreenWidth;
        int totalWidth, totalHeight;
        struct Position
            {
                int x;
                int y;
            } mPosition;
        std::vector<std::vector<Position>> mGrid;
        std::vector<std::vector<cRoom>> mRooms;
        Player *mPlayer;
    public:
        cGame();
        cGame(int density, int screenWidth, int screenHeight, Player *player);
        ~cGame();
        void Update();
};

#endif