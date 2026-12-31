#ifndef __PLAYER_HPP__
#define __PLAYER_HPP__

#include <cstddef>
#include <vector>
#include <raylib.h>

class Player
{
    public:
        static constexpr float kRadius = 14.0f;
        void DrawPlayer();
        void ResetTrail();
        Vector2 GetPosition() const;
        void SetPosition(Vector2 position);
        void SetScale(float scale);
        void SetColor(Color color);
    private:
        struct TrailPoint {
            Vector2 position = {0.0f, 0.0f};
            float life = 1.0f;
        };
        // Short-lived brush stroke left behind the player.
        static constexpr float kTrailLifetime = 0.22f;
        static constexpr size_t kMaxTrailPoints = 48;

        // TODO:
        // Make player "model" - a circle :) [x]
        // Make it move with mouse [x]
        // Make it move with arrows? [-]
        // (future) Let it be more than one [ ]
        Vector2 position_ = {0.0f, 0.0f};
        float scale_ = 1.0f;
        Color color_ = WHITE;
        std::vector<TrailPoint> trail_;
        Vector2 lastTrailPosition_ = {0.0f, 0.0f};
        bool hasTrailAnchor_ = false;
};

#endif
