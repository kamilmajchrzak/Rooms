#ifndef __PLAYER_HPP__
#define __PLAYER_HPP__

#include <raylib.h>
#include "ISubject.h"

class Player : public ISubject
{
    public:
        void DrawPlayer();
        Vector2 GetPosition();
        void notify() override;
        void addObserver(IObserver *observer) override;
        void removeObserver(IObserver *observer) override;
    private:
        // TODO:
        // Make player "model" - a circle :) [x]
        // Make it move with mouse [x]
        // Make it move with arrows? [-]
        // (future) Let it be more than one [ ]
        Vector2 position_;
        std::vector<IObserver*> mObservers;
};

#endif