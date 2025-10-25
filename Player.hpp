#ifndef __PLAYER_HPP__
#define __PLAYER_HPP__

#include <raylib.h>
#include "ISubject.h"

class Player
{
    private:
        // TODO:
        // Make player "model" - a circle :) [x]
        // Make it move with mouse [x]
        // Make it move with arrows? [ ]
        // (future) Let it be more than one [ ]
        Vector2 position;
        //std::vector<IObserver *> mObservers;
    public:
        // void addObserver(IObserver *observer) override;
        // void removeObserver(IObserver *observer) override;
        // void notify() override;
        void drawPlayer();
        Vector2 getPosition();
};

#endif