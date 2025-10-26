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
        struct position_
        {
            int x_;
            int y_;
        } mPosition;
        std::array<std::array<position_,4>,4> mPositions;
};

#endif 