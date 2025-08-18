#ifndef __PLAYER_HPP__
#define __PLAYER_HPP__

#include <raylib.h>

class Player
{
    private:
        // TODO:
        // Make player "model" - a circle :) [x]
        // Make it move with mouse [x]
        // Make it move with arrows? [ ]
        // (future) Let it be more than one [ ]
        Vector2 position;
    public:
        void drawPlayer();
        Vector2 getPosition();
};

#endif