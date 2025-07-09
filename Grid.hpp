#ifndef __GRID_HPP__
#define __GRID_HPP__

#include <raylib.h>
#include <array>

class Grid
{
    public:
        Grid() = delete;
        Grid(int density);
        ~Grid();
    private:
        struct Position
        {
            int x;
            int y;
        } mPosition;
        std::array<std::array<Position,4>,4> mPositions;
};

#endif 