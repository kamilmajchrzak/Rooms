#include "Player.hpp"

#include <algorithm>
#include <cmath>
#include <raylib.h>
#include "raymath.h"
#include "rlgl.h"
#include "GameCursor.hpp"

void Player::ResetTrail() {
        trail_.clear();
        hasTrailAnchor_ = false;
}

void Player::DrawPlayer() {
        gamecursor::SetVisible(false);

        const float scale = std::max(scale_, 0.01f);
        const float r = kRadius * scale;
        const float dt = std::min(GetFrameTime(), 0.1f);

        for (auto &point : trail_) {
                point.life -= dt / kTrailLifetime;
        }
        trail_.erase(std::remove_if(trail_.begin(), trail_.end(),
                                    [](const TrailPoint &point) { return point.life <= 0.0f; }),
                     trail_.end());

        if (!hasTrailAnchor_) {
                lastTrailPosition_ = position_;
                hasTrailAnchor_ = true;
        } else {
                const float dx = position_.x - lastTrailPosition_.x;
                const float dy = position_.y - lastTrailPosition_.y;
                const float distance = sqrtf(dx * dx + dy * dy);
                if (distance > 300.0f * scale) {
                        // Teleport/respawn: do not draw a stroke across the level.
                        trail_.clear();
                        lastTrailPosition_ = position_;
                } else if (distance >= 0.75f * scale) {
                        trail_.push_back({ position_, 1.0f });
                        if (trail_.size() > kMaxTrailPoints) {
                                trail_.erase(trail_.begin(), trail_.begin() +
                                             static_cast<long>(trail_.size() - kMaxTrailPoints));
                        }
                        lastTrailPosition_ = position_;
                }
        }

        // Paint-brush stroke: a single smooth ribbon (no overlapping circles)
        // whose alpha fades quickly from the brush toward the tail.
        if (trail_.size() >= 2) {
                const size_t count = trail_.size();
                std::vector<Vector2> normals(count);
                for (size_t i = 0; i < count; i++) {
                        Vector2 tangent;
                        if (i == 0) {
                                tangent = Vector2Subtract(trail_[1].position, trail_[0].position);
                        } else if (i + 1 == count) {
                                tangent = Vector2Subtract(trail_[count - 1].position,
                                                          trail_[count - 2].position);
                        } else {
                                tangent = Vector2Subtract(trail_[i + 1].position,
                                                          trail_[i - 1].position);
                        }
                        const float len = sqrtf((tangent.x * tangent.x) + (tangent.y * tangent.y));
                        if (len > 0.0001f) {
                                tangent.x /= len;
                                tangent.y /= len;
                        } else {
                                tangent = { 1.0f, 0.0f };
                        }
                        normals[i] = { -tangent.y, tangent.x };
                }

                auto colorAt = [&](size_t index) {
                        const float life = Clamp(trail_[index].life, 0.0f, 1.0f);
                        const float alpha = powf(life, 1.35f);
                        return Color{
                                color_.r, color_.g, color_.b,
                                static_cast<unsigned char>(alpha * 255.0f)
                        };
                };

                const float halfWidth = r * 0.92f;
                rlSetTexture(rlGetTextureIdDefault());
                rlBegin(RL_TRIANGLES);
                for (size_t i = 0; i + 1 < count; i++) {
                        const Vector2 a = trail_[i].position;
                        const Vector2 b = trail_[i + 1].position;
                        if (a.x == b.x && a.y == b.y) continue;

                        const Vector2 n0 = normals[i];
                        const Vector2 n1 = normals[i + 1];
                        const Vector2 aL = { a.x - n0.x * halfWidth, a.y - n0.y * halfWidth };
                        const Vector2 aR = { a.x + n0.x * halfWidth, a.y + n0.y * halfWidth };
                        const Vector2 bL = { b.x - n1.x * halfWidth, b.y - n1.y * halfWidth };
                        const Vector2 bR = { b.x + n1.x * halfWidth, b.y + n1.y * halfWidth };

                        const Color ca = colorAt(i);
                        const Color cb = colorAt(i + 1);
                        // Triangles are ordered for raylib's counter-clockwise winding.
                        rlColor4ub(ca.r, ca.g, ca.b, ca.a);
                        rlVertex2f(aL.x, aL.y);
                        rlColor4ub(ca.r, ca.g, ca.b, ca.a);
                        rlVertex2f(aR.x, aR.y);
                        rlColor4ub(cb.r, cb.g, cb.b, cb.a);
                        rlVertex2f(bL.x, bL.y);

                        rlColor4ub(ca.r, ca.g, ca.b, ca.a);
                        rlVertex2f(aR.x, aR.y);
                        rlColor4ub(cb.r, cb.g, cb.b, cb.a);
                        rlVertex2f(bR.x, bR.y);
                        rlColor4ub(cb.r, cb.g, cb.b, cb.a);
                        rlVertex2f(bL.x, bL.y);
                }
                rlEnd();
        }

        DrawCircleV(position_, r + (2.5f * scale), Color{ 0, 0, 0, 170 });
        DrawCircleV(position_, r, color_);
}

Vector2 Player::GetPosition() const {
        return position_;
}

void Player::SetPosition(Vector2 position) {
        position_ = position;
}

void Player::SetScale(float scale) {
        scale_ = scale;
}

void Player::SetColor(Color color) {
        color_ = color;
}
