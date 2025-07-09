#ifndef __GAME_HPP__
#define __GAME_HPP__

#include <raylib.h>
#include "Room.hpp"
#include <vector>
class cGame
{
    private:
        int density;
        cRoom mRoom;
        int mscreenHeight;
        int mscreenWidth;
        int totalWidth, totalHeight;
        struct Position
            {
                int x;
                int y;
            } mPosition;
        std::vector<std::vector<Position>> mGrid;
        std::vector<std::vector<cRoom>> mRooms;
    public:
        cGame();
        cGame(int density, int screenWidth, int screenHeight);
        ~cGame();
        void Update();
};

#endif