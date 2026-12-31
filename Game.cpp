#include "Game.hpp"
#include "VirtualDisplay.hpp"
#include "TouchInput.hpp"

#include <algorithm>
#include <cmath>
#include <iostream>
#include <ostream>
#include <string>

using namespace std;
//TODO:
//Make game create Grid as dense as the player might want ie. 4x4, 5x5, 10x10 etc.
//Make rotate rooms by a color, when the player is inside
Game::Game(int density, int screenWidth, int screenHeight, Player* player,
           levelgen::Difficulty difficulty,
           ControlScheme control,
           GameMode mode,
           const KeyBindings& p1Keys,
           const KeyBindings& p2Keys,
           Player* player2,
           bool twinStart,
           int minotaurCount,
           bool bonusesEnabled,
           int colorCount)
    : density_(std::clamp(density, kMinSize, kMaxSize)),
      gap_(10),
      screen_height_(screenHeight),
      screen_width_(screenWidth),
      player_(player),
      player2_(player2),
      p1Keys_(p1Keys),
      p2Keys_(p2Keys),
      difficulty_(difficulty),
      control_(control),
      mode_(mode),
      twinStart_(twinStart),
      minotaurCount_(std::clamp(minotaurCount, 0, kMaxMinotaurs)),
      bonusesEnabled_(bonusesEnabled),
      colorCount_(std::clamp(colorCount, 1, 7))
{
    world_center_.x = (screenWidth / 2);
    world_center_.y = (screenHeight / 2);
    rng_.seed(std::random_device{}());
    touchinput::ResetForNewGame();
    RegenerateLevel();
    timerResetRequested_ = false;
}

Game::Game(const levelgen::LevelSpec& spec, int screenWidth, int screenHeight, Player* player,
           levelgen::Difficulty difficulty,
           ControlScheme control,
           GameMode mode,
           const KeyBindings& p1Keys,
           const KeyBindings& p2Keys,
           Player* player2,
           bool twinStart,
           int minotaurCount,
           bool bonusesEnabled,
           int colorCount)
    : density_(std::clamp(spec.size, kMinSize, kMaxSize)),
      gap_(10),
      screen_height_(screenHeight),
      screen_width_(screenWidth),
      player_(player),
      player2_(player2),
      p1Keys_(p1Keys),
      p2Keys_(p2Keys),
      difficulty_(difficulty),
      control_(control),
      mode_(mode),
      twinStart_(twinStart),
      minotaurCount_(std::clamp(minotaurCount, 0, kMaxMinotaurs)),
      bonusesEnabled_(bonusesEnabled),
      colorCount_(std::clamp(colorCount, 1, 7))
{
    world_center_.x = (screenWidth / 2);
    world_center_.y = (screenHeight / 2);
    rng_.seed(std::random_device{}());
    touchinput::ResetForNewGame();

    ResizeLevel(density_);
    const int expectedRooms = density_ * density_;
    if (spec.rooms.size() != static_cast<size_t>(expectedRooms) ||
        spec.spawnIndex < 0 || spec.spawnIndex >= expectedRooms ||
        spec.starIndex < 0 || spec.starIndex >= expectedRooms)
    {
        RegenerateLevel();
        timerResetRequested_ = false;
        return;
    }

    ClearBonusEffects();
    levelgen::LevelSpec applied = spec;
    applied.size = density_;
    if (bonusesEnabled_)
    {
        AssignBonusPositions(applied);
        bonusSmileyIndex_ = applied.bonusSmileyIndex;
        bonusXIndex_ = applied.bonusXIndex;
    }
    else
    {
        bonusSmileyIndex_ = -1;
        bonusXIndex_ = -1;
    }

    for (int c = 0; c < density_; c++)
    {
        for (int r = 0; r < density_; r++)
        {
            const int idx = (c * density_) + r;
            const levelgen::RoomSpec &roomSpec = applied.rooms[idx];
            cRoom &room = vrooms_.at(c).at(r);
            room.Configure(roomSpec.color, roomSpec.doors, idx == applied.starIndex);
            if (idx == bonusSmileyIndex_) room.SetBonus(RoomBonus::Smiley);
            else if (idx == bonusXIndex_) room.SetBonus(RoomBonus::X);
        }
    }
    SpawnPlayerInRoom(applied.spawnIndex);
    SpawnMinotaurs();
    won_ = false;
    lost_ = false;
    winner_ = 0;
    timerResetRequested_ = true;
}

Game::Game(const OnlineSnapshot& snapshot, int screenWidth, int screenHeight,
           Player* player, Player* player2, const KeyBindings& p2Keys)
    : density_(std::clamp(static_cast<int>(snapshot.size), kMinSize, kMaxSize)),
      gap_(10),
      screen_height_(screenHeight),
      screen_width_(screenWidth),
      player_(player),
      player2_(player2),
      p2Keys_(p2Keys),
      difficulty_(static_cast<levelgen::Difficulty>(std::clamp(static_cast<int>(snapshot.difficulty), 0, 2))),
      control_(static_cast<ControlScheme>(std::clamp(static_cast<int>(snapshot.control), 0, 1))),
      mode_(static_cast<GameMode>(std::clamp(static_cast<int>(snapshot.mode), 0, 2))),
      minotaurCount_(static_cast<int>(snapshot.minotaurs.size()))
{
    world_center_.x = (screenWidth / 2);
    world_center_.y = (screenHeight / 2);
    rng_.seed(std::random_device{}());
    touchinput::ResetForNewGame();
    clientMode_ = true;
    remoteP2_ = true;
    ApplyNetworkSnapshot(snapshot);
    timerResetRequested_ = false;
}

void Game::ApplyNetworkSnapshot(const OnlineSnapshot& snapshot)
{
    const int newSize = std::clamp(static_cast<int>(snapshot.size), kMinSize, kMaxSize);
    const bool layoutChanged = (newSize != density_) || vrooms_.empty();
    if (layoutChanged)
    {
        density_ = newSize;
        ResizeLevel(density_);
    }

    const int expectedRooms = density_ * density_;
    if (snapshot.rooms.size() != static_cast<size_t>(expectedRooms))
    {
        return;
    }

    const bool doorsOpen = snapshot.openBonusActive != 0;
    for (int c = 0; c < density_; c++)
    {
        for (int r = 0; r < density_; r++)
        {
            const int idx = (c * density_) + r;
            const NetRoomState &rs = snapshot.rooms[idx];
            cRoom &room = vrooms_.at(c).at(r);
            room.SyncNetworkState(rs.color, rs.doors,
                                  (rs.bonusAndStar & 0x80) != 0,
                                  static_cast<int>(rs.turns),
                                  static_cast<RoomBonus>(rs.bonusAndStar & 0x03),
                                  doorsOpen,
                                  rs.colorOverride);
            // Keep the room layout lookup consistent for any future move.
            if (idx == 0)
            {
                spawnCol_ = c;
                spawnRow_ = r;
            }
        }
    }

    openBonusActive_ = snapshot.openBonusActive != 0;
    openBonusTime_ = snapshot.openBonusTime;
    colorBonusActive_ = snapshot.colorBonusActive != 0;
    colorBonusTime_ = snapshot.colorBonusTime;

    const Vector2 p1Pos = { snapshot.p1.x, snapshot.p1.y };
    const Vector2 p2Pos = { snapshot.p2.x, snapshot.p2.y };
    if (player_ != nullptr)
    {
        player_->SetPosition(p1Pos);
    }
    p1Move_.from = p1Pos;
    p1Move_.to = p1Pos;
    p1Move_.animating = false;

    if (player2_ != nullptr)
    {
        player2_->SetPosition(p2Pos);
    }
    p2Move_.from = p2Pos;
    p2Move_.to = p2Pos;
    p2Move_.animating = false;

    minotaurs_.clear();
    minotaurs_.reserve(snapshot.minotaurs.size());
    for (const NetVec2 &pos : snapshot.minotaurs)
    {
        Minotaur minotaur;
        minotaur.position = { pos.x, pos.y };
        minotaur.from = minotaur.position;
        minotaur.to = minotaur.position;
        minotaur.moving = false;
        minotaurs_.push_back(minotaur);
    }

    p1Alive_ = snapshot.p1Alive != 0;
    p2Alive_ = snapshot.p2Alive != 0;
    won_ = snapshot.won != 0;
    lost_ = snapshot.lost != 0;
    winner_ = snapshot.winner;
    playerInitialized_ = true;

    if (!hasSnapshotRound_ || snapshot.roundId != lastSnapshotRoundId_ || layoutChanged)
    {
        if (player_ != nullptr) player_->ResetTrail();
        if (player2_ != nullptr) player2_->ResetTrail();
        lastSnapshotRoundId_ = snapshot.roundId;
        hasSnapshotRound_ = true;
    }
}

OnlineSnapshot Game::BuildSnapshot(uint32_t roundId) const
{
    OnlineSnapshot snapshot;
    snapshot.roundId = roundId;
    snapshot.size = static_cast<uint8_t>(density_);
    snapshot.difficulty = static_cast<uint8_t>(static_cast<int>(difficulty_));
    snapshot.mode = static_cast<uint8_t>(static_cast<int>(mode_));
    snapshot.control = static_cast<uint8_t>(static_cast<int>(control_));
    snapshot.won = won_ ? 1 : 0;
    snapshot.lost = lost_ ? 1 : 0;
    snapshot.winner = static_cast<uint8_t>(std::clamp(winner_, 0, 2));
    snapshot.p1Alive = p1Alive_ ? 1 : 0;
    snapshot.p2Alive = p2Alive_ ? 1 : 0;
    snapshot.openBonusActive = openBonusActive_ ? 1 : 0;
    snapshot.openBonusTime = openBonusTime_;
    snapshot.colorBonusActive = colorBonusActive_ ? 1 : 0;
    snapshot.colorBonusTime = colorBonusTime_;

    if (player_ != nullptr)
    {
        const Vector2 p1 = player_->GetPosition();
        snapshot.p1 = { p1.x, p1.y };
    }
    if (player2_ != nullptr)
    {
        const Vector2 p2 = player2_->GetPosition();
        snapshot.p2 = { p2.x, p2.y };
    }

    snapshot.minotaurs.reserve(minotaurs_.size());
    for (const auto &minotaur : minotaurs_)
    {
        snapshot.minotaurs.push_back({ minotaur.position.x, minotaur.position.y });
    }

    snapshot.rooms.resize(static_cast<size_t>(density_ * density_));
    for (int c = 0; c < density_; c++)
    {
        for (int r = 0; r < density_; r++)
        {
            const int idx = (c * density_) + r;
            const cRoom &room = vrooms_.at(c).at(r);
            NetRoomState state;
            state.color = static_cast<uint8_t>(room.GetBaseColorIndex());
            state.doors = static_cast<uint8_t>(room.GetDoorMask() & 0xF);
            state.steps = static_cast<uint8_t>(room.GetRotationSteps() & 0x3);
            uint8_t bonusAndStar = static_cast<uint8_t>(room.GetBonus()) & 0x03;
            if (room.HasStar()) bonusAndStar |= 0x80;
            state.bonusAndStar = bonusAndStar;
            state.colorOverride = static_cast<int8_t>(room.GetColorOverride());
            state.turns = static_cast<uint16_t>(std::clamp(room.GetTotalRotationSteps(), 0, 65535));
            snapshot.rooms[idx] = state;
        }
    }
    return snapshot;
}

void Game::RebuildGrid()
{
    const float roomLength = room_.GetLength();
    const float stride = roomLength * 2 + gap_;
    all_rooms_width_ = static_cast<int>((density_ * stride) - gap_);
    all_rooms_height_ = static_cast<int>((density_ * stride) - gap_);

    // Scale the whole level so it always fits centered in the window. On
    // phones the board fills the smaller screen dimension edge-to-edge: full
    // width in portrait and full height in landscape.
    const bool mobile = touchinput::IsMobileLayout();
    const float margin = mobile ? 0.0f : 60.0f;
    const float availableWidth = fmaxf(1.0f, screen_width_ - (2.0f * margin));
    const float availableHeight = fmaxf(1.0f, screen_height_ - (2.0f * margin));
    const float scaleX = availableWidth / static_cast<float>(all_rooms_width_);
    const float scaleY = availableHeight / static_cast<float>(all_rooms_height_);
    const float fitScale = fminf(scaleX, scaleY);
    levelScale_ = mobile ? fitScale : fminf(1.0f, fitScale);
    if (player_ != nullptr)
    {
        player_->SetScale(levelScale_);
    }
    if (player2_ != nullptr)
    {
        player2_->SetScale(levelScale_);
    }

    // Store room centers relative to the level center (unscaled).
    grid_.resize(density_);
    const float half = (density_ - 1) / 2.0f;
    for (int c = 0; c < density_; c++)
    {
        grid_[c].resize(density_);
        for (int r = 0; r < density_; r++)
        {
            grid_[c][r].x = (r - half) * stride;
            grid_[c][r].y = (c - half) * stride;
        }
    }
}

void Game::ResizeLevel(int newDensity)
{
    if (newDensity < kMinSize) newDensity = kMinSize;
    if (newDensity > kMaxSize) newDensity = kMaxSize;
    density_ = newDensity;
    RebuildGrid();

    vrooms_.resize(density_);
    for (int c = 0; c < density_; c++)
    {
        vrooms_[c].resize(density_);
    }
}

float Game::PlayerRadius() const
{
    return Player::kRadius * levelScale_;
}

Vector2 Game::GetRoomCenter(int c, int r) const
{
    return {
        world_center_.x + (grid_.at(c).at(r).x * levelScale_),
        world_center_.y + (grid_.at(c).at(r).y * levelScale_)
    };
}

void Game::ResolvePlayerCollisions(Vector2 &position) const
{
    const float radius = PlayerRadius();
    const float halfWidth = (all_rooms_width_ * levelScale_) / 2.0f;
    const float halfHeight = (all_rooms_height_ * levelScale_) / 2.0f;

    auto clampToLevel = [&]() {
        position.x = Clamp(position.x,
                           world_center_.x - halfWidth + radius,
                           world_center_.x + halfWidth - radius);
        position.y = Clamp(position.y,
                           world_center_.y - halfHeight + radius,
                           world_center_.y + halfHeight - radius);
    };

    clampToLevel();
    for (int pass = 0; pass < 4; pass++)
    {
        bool collided = false;
        for (int c = 0; c < density_; c++)
        {
            for (int r = 0; r < density_; r++)
            {
                const Vector2 center = GetRoomCenter(c, r);
                if (vrooms_.at(c).at(r).ResolveCollision(position, radius, center, 2.0f * levelScale_))
                {
                    collided = true;
                }
            }
        }
        clampToLevel();
        if (!collided) break;
    }
}

void Game::SpawnPlayerInRoom(int roomIndex)
{
    const int total = density_ * density_;
    if (total <= 0) return;
    roomIndex = ((roomIndex % total) + total) % total;

    const int c = roomIndex / density_;
    const int r = roomIndex % density_;
    const Vector2 roomCenter = GetRoomCenter(c, r);
    spawnCol_ = c;
    spawnRow_ = r;

    p1Alive_ = true;
    p2Alive_ = true;

    p1Move_ = MoveState{};
    p1Move_.roomCol = c;
    p1Move_.roomRow = r;
    p1Move_.from = roomCenter;
    p1Move_.to = roomCenter;

    if (player_ != nullptr)
    {
        player_->SetPosition(roomCenter);
        player_->ResetTrail();
    }

    if (player2_ != nullptr)
    {
        int p2Col = c;
        int p2Row = r;
        if (!twinStart_)
        {
            // Random separate spawn room for the second player: avoid the
            // first player's room and the star, and prefer rooms with a door.
            std::vector<int> preferred;
            std::vector<int> fallback;
            for (int pc = 0; pc < density_; pc++)
            {
                for (int pr = 0; pr < density_; pr++)
                {
                    const int idx = (pc * density_) + pr;
                    if (idx == roomIndex) continue;
                    const cRoom &candidate = vrooms_.at(pc).at(pr);
                    if (candidate.HasStar()) continue;
                    if (candidate.GetDoorMask() != 0)
                    {
                        preferred.push_back(idx);
                    }
                    else
                    {
                        fallback.push_back(idx);
                    }
                }
            }
            std::vector<int> &pool = preferred.empty() ? fallback : preferred;
            if (!pool.empty())
            {
                const int pick = pool[rng_() % pool.size()];
                p2Col = pick / density_;
                p2Row = pick % density_;
            }
        }

        const Vector2 p2Center = GetRoomCenter(p2Col, p2Row);
        p2Move_ = MoveState{};
        p2Move_.roomCol = p2Col;
        p2Move_.roomRow = p2Row;
        p2Move_.from = p2Center;
        p2Move_.to = p2Center;
        player2_->SetPosition(p2Center);
        player2_->ResetTrail();
    }
    else
    {
        p2Move_ = MoveState{};
        p2Move_.roomCol = c;
        p2Move_.roomRow = r;
    }

    // Keep the hidden cursor at the room center so mouse-following does not
    // immediately drag the player out of the spawn room.
    if (IsWindowReady())
    {
        vdisplay::WarpMouse(roomCenter);
    }
    skipMouseFrame_ = true;
    playerInitialized_ = true;
    UpdateCoopPositions();
}

void Game::AssignBonusPositions(levelgen::LevelSpec &spec)
{
    const int roomCount = spec.size * spec.size;
    auto validBonus = [&](int idx, int other) {
        return idx >= 0 && idx < roomCount &&
               idx != spec.spawnIndex && idx != spec.starIndex && idx != other;
    };

    if (!validBonus(spec.bonusSmileyIndex, spec.bonusXIndex)) {
        spec.bonusSmileyIndex = -1;
    }
    if (!validBonus(spec.bonusXIndex, spec.bonusSmileyIndex)) {
        spec.bonusXIndex = -1;
    }

    std::vector<int> pool;
    pool.reserve(static_cast<size_t>(roomCount));
    for (int i = 0; i < roomCount; i++) {
        if (i == spec.spawnIndex || i == spec.starIndex) continue;
        if (i == spec.bonusSmileyIndex || i == spec.bonusXIndex) continue;
        pool.push_back(i);
    }
    std::shuffle(pool.begin(), pool.end(), rng_);
    size_t next = 0;
    if (spec.bonusSmileyIndex < 0 && next < pool.size()) {
        spec.bonusSmileyIndex = pool[next++];
    }
    if (spec.bonusXIndex < 0 && next < pool.size()) {
        spec.bonusXIndex = pool[next++];
    }
}

void Game::ClearBonusEffects()
{
    openBonusActive_ = false;
    openBonusTime_ = 0.0f;
    colorBonusActive_ = false;
    colorBonusTime_ = 0.0f;
    colorBonusColor_ = 0;
    for (int c = 0; c < static_cast<int>(vrooms_.size()); c++)
    {
        for (int r = 0; r < static_cast<int>(vrooms_[c].size()); r++)
        {
            vrooms_[c][r].SetDoorsOpenOverride(false);
            vrooms_[c][r].SetColorOverride(-1);
            vrooms_[c][r].SetBonus(RoomBonus::None);
        }
    }
}

void Game::RegenerateLevel()
{
    ResizeLevel(density_);
    ClearBonusEffects();

    levelgen::LevelSpec spec = levelgen::GenerateLevel(density_, difficulty_, rng_, colorCount_);
    if (bonusesEnabled_)
    {
        AssignBonusPositions(spec);
        bonusSmileyIndex_ = spec.bonusSmileyIndex;
        bonusXIndex_ = spec.bonusXIndex;
    }
    else
    {
        bonusSmileyIndex_ = -1;
        bonusXIndex_ = -1;
    }

    for (int c = 0; c < density_; c++)
    {
        for (int r = 0; r < density_; r++)
        {
            const int idx = (c * density_) + r;
            const levelgen::RoomSpec &roomSpec = spec.rooms[idx];
            cRoom &room = vrooms_.at(c).at(r);
            room.Configure(roomSpec.color, roomSpec.doors, idx == spec.starIndex);
            if (idx == bonusSmileyIndex_) room.SetBonus(RoomBonus::Smiley);
            else if (idx == bonusXIndex_) room.SetBonus(RoomBonus::X);
        }
    }

    SpawnPlayerInRoom(spec.spawnIndex);
    SpawnMinotaurs();
    won_ = false;
    lost_ = false;
    winner_ = 0;
    timerResetRequested_ = true;
}

bool Game::IsWon() const
{
    return won_;
}

bool Game::IsLost() const
{
    return lost_;
}

int Game::GetWinner() const
{
    return winner_;
}

bool Game::IsPlayer1Alive() const
{
    return p1Alive_;
}

bool Game::IsPlayer2Alive() const
{
    return p2Alive_;
}

bool Game::ConsumeTimerReset()
{
    const bool requested = timerResetRequested_;
    timerResetRequested_ = false;
    return requested;
}

int Game::GetSize() const
{
    return density_;
}

levelgen::Difficulty Game::GetDifficulty() const
{
    return difficulty_;
}

int Game::GetColorCount() const
{
    return colorCount_;
}

levelgen::LevelSpec Game::GetLevelSpec() const
{
    levelgen::LevelSpec spec;
    spec.size = density_;
    spec.rooms.resize(static_cast<size_t>(density_ * density_));

    int starIndex = 0;
    for (int c = 0; c < density_; c++)
    {
        for (int r = 0; r < density_; r++)
        {
            const int idx = (c * density_) + r;
            const cRoom &room = vrooms_.at(c).at(r);
            const int doors = levelgen::RotateMask(room.GetDoorMask(), room.GetRotationSteps());
            spec.rooms[idx].color = static_cast<unsigned char>(room.GetBaseColorIndex());
            spec.rooms[idx].doors = static_cast<unsigned char>(doors);
            if (room.HasStar())
            {
                starIndex = idx;
            }
        }
    }
    spec.spawnIndex = (spawnCol_ * density_) + spawnRow_;
    spec.starIndex = starIndex;
    spec.bonusSmileyIndex = bonusesEnabled_ ? bonusSmileyIndex_ : -1;
    spec.bonusXIndex = bonusesEnabled_ ? bonusXIndex_ : -1;
    return spec;
}

ControlScheme Game::GetControl() const
{
    return control_;
}

GameMode Game::GetMode() const
{
    return mode_;
}

bool Game::HasSecondPlayer() const
{
    return player2_ != nullptr;
}

bool Game::HasBonusesEnabled() const
{
    return bonusesEnabled_;
}

bool Game::HasOpenBonus() const
{
    return openBonusActive_;
}

float Game::OpenBonusTimeLeft() const
{
    return openBonusActive_ ? openBonusTime_ : 0.0f;
}

bool Game::HasColorBonus() const
{
    return colorBonusActive_;
}

float Game::ColorBonusTimeLeft() const
{
    return colorBonusActive_ ? colorBonusTime_ : 0.0f;
}

void Game::SetInputEnabled(bool enabled)
{
    inputEnabled_ = enabled;
}

void Game::SetRemotePlayer2(bool enabled)
{
    remoteP2_ = enabled;
}

bool Game::IsRemotePlayer2() const
{
    return remoteP2_;
}

bool Game::IsNetworkClient() const
{
    return clientMode_;
}

void Game::ApplyRemoteAction(int action)
{
    if (!remoteP2_ || !inputEnabled_ || won_ || lost_ || player2_ == nullptr || !p2Alive_)
    {
        return;
    }

    if (action == static_cast<int>(NetAction::Rotate))
    {
        if (!p2Move_.animating)
        {
            RotateColorAtPlayer(player2_);
        }
        return;
    }
    if (p2Move_.animating)
    {
        return;
    }

    switch (static_cast<NetAction>(action))
    {
        case NetAction::Up:    TryStartRoomMove(player2_, p2Move_, -1, 0); break;
        case NetAction::Down:  TryStartRoomMove(player2_, p2Move_, 1, 0); break;
        case NetAction::Left:  TryStartRoomMove(player2_, p2Move_, 0, -1); break;
        case NetAction::Right: TryStartRoomMove(player2_, p2Move_, 0, 1); break;
        case NetAction::Rotate: break;
    }
}

bool Game::IsPlayerAtStar(const Player *player) const
{
    if (player == nullptr) return false;
    const float playerRadius = PlayerRadius();
    const Vector2 playerPosition = player->GetPosition();
    for (int c = 0; c < density_; c++)
    {
        for (int r = 0; r < density_; r++)
        {
            if (!vrooms_.at(c).at(r).HasStar()) continue;
            const Vector2 center = GetRoomCenter(c, r);
            const float starRadius = cRoom::kStarRadius * 2.0f * levelScale_;
            const float dx = playerPosition.x - center.x;
            const float dy = playerPosition.y - center.y;
            const float reach = playerRadius + starRadius;
            if ((dx * dx) + (dy * dy) <= reach * reach)
            {
                return true;
            }
        }
    }
    return false;
}

bool Game::IsStarCollision() const
{
    return IsPlayerAtStar(player_) || IsPlayerAtStar(player2_);
}

bool Game::FindRoomAtPosition(Vector2 position, int &outCol, int &outRow) const
{
    const float roomHalfSize = room_.GetLength() * levelScale_;
    for (int c = 0; c < density_; c++)
    {
        for (int r = 0; r < density_; r++)
        {
            const Vector2 center = GetRoomCenter(c, r);
            if (fabs(position.x - center.x) <= roomHalfSize &&
                fabs(position.y - center.y) <= roomHalfSize)
            {
                outCol = c;
                outRow = r;
                return true;
            }
        }
    }
    return false;
}

void Game::RotateColor(int colorIndex)
{
    for (int c = 0; c < density_; c++)
    {
        for (int r = 0; r < density_; r++)
        {
            if (vrooms_.at(c).at(r).GetColorIndex() == colorIndex)
            {
                vrooms_.at(c).at(r).TriggerRotation();
            }
        }
    }
}

void Game::RotateColorAtPlayer(const Player *player)
{
    if (player == nullptr) return;
    int playerCol = -1;
    int playerRow = -1;
    if (!FindRoomAtPosition(player->GetPosition(), playerCol, playerRow)) return;
    const int playerRoomColor = vrooms_.at(playerCol).at(playerRow).GetColorIndex();
    RotateColor(playerRoomColor);
}

void Game::TryStartRoomMove(Player *player, MoveState &move, int deltaCol, int deltaRow)
{
    if (player == nullptr) return;
    if (move.animating || (deltaCol == 0 && deltaRow == 0)) return;

    const int nextCol = move.roomCol + deltaCol;
    const int nextRow = move.roomRow + deltaRow;
    if (nextCol < 0 || nextCol >= density_ || nextRow < 0 || nextRow >= density_) return;

    cRoom &current = vrooms_.at(move.roomCol).at(move.roomRow);
    cRoom &next = vrooms_.at(nextCol).at(nextRow);
    if (current.IsRotating() || next.IsRotating()) return;

    int side = -1; // 0=N, 1=E, 2=S, 3=W
    if (deltaCol == -1) side = 0;
    else if (deltaRow == 1) side = 1;
    else if (deltaCol == 1) side = 2;
    else if (deltaRow == -1) side = 3;
    if (side < 0) return;

    // During the ":)" bonus every wall gap is open, so doors do not block.
    if (!openBonusActive_)
    {
        const int curMask = levelgen::RotateMask(current.GetDoorMask(), current.GetRotationSteps());
        const int nextMask = levelgen::RotateMask(next.GetDoorMask(), next.GetRotationSteps());
        const int opposite = (side + 2) & 3;
        if ((curMask & (1 << side)) == 0) return;
        if ((nextMask & (1 << opposite)) == 0) return;
    }

    bool otherInDestination = false;
    if (player == player2_)
    {
        if (player_ != nullptr)
        {
            if (control_ == ControlScheme::Mouse && !touchinput::IsTouchMode())
            {
                int otherCol = -1;
                int otherRow = -1;
                if (FindRoomAtPosition(player_->GetPosition(), otherCol, otherRow))
                {
                    otherInDestination = (otherCol == nextCol && otherRow == nextRow);
                }
            }
            else
            {
                otherInDestination = (p1Move_.roomCol == nextCol && p1Move_.roomRow == nextRow);
            }
        }
    }
    else if (player2_ != nullptr)
    {
        otherInDestination = (p2Move_.roomCol == nextCol && p2Move_.roomRow == nextRow);
    }

    move.from = player->GetPosition();
    move.to = GetRoomCenter(nextCol, nextRow);
    if (otherInDestination)
    {
        // Split the destination room evenly only when both players share it.
        move.to.x += (player == player2_ ? 1.0f : -1.0f) * kSharedRoomOffset * levelScale_;
    }
    move.frame = 0;
    move.animating = true;
    move.roomCol = nextCol;
    move.roomRow = nextRow;
}

void Game::UpdateKeyboardMove(Player *player, MoveState &move)
{
    if (!move.animating) return;

    move.frame++;
    if (move.frame >= kMoveFrames)
    {
        player->SetPosition(move.to);
        move.animating = false;
        move.frame = kMoveFrames;
        return;
    }

    const float t = static_cast<float>(move.frame) / static_cast<float>(kMoveFrames);
    // Smoothstep easing: nice quick 10-frame hop between room centers.
    const float eased = t * t * (3.0f - 2.0f * t);
    Vector2 pos = {
        move.from.x + (move.to.x - move.from.x) * eased,
        move.from.y + (move.to.y - move.from.y) * eased
    };
    player->SetPosition(pos);
}

void Game::UpdatePlayerKeyboard(Player *player, MoveState &move, const KeyBindings &keys)
{
    if (player == nullptr) return;
    if (move.animating)
    {
        UpdateKeyboardMove(player, move);
        return;
    }

    int deltaCol = 0;
    int deltaRow = 0;
    if (IsKeyPressed(keys.up))         deltaCol = -1;
    else if (IsKeyPressed(keys.down))  deltaCol = 1;
    else if (IsKeyPressed(keys.left))  deltaRow = -1;
    else if (IsKeyPressed(keys.right)) deltaRow = 1;

    if (deltaCol != 0 || deltaRow != 0)
    {
        TryStartRoomMove(player, move, deltaCol, deltaRow);
    }
}

void Game::UpdateCoopPositions()
{
    if (!playerInitialized_ || player_ == nullptr) return;

    int p1Col = -1;
    int p1Row = -1;
    int p2Col = -1;
    int p2Row = -1;
    bool p1HasRoom = false;
    bool p2HasRoom = false;

    const bool p1UsesRoomState = control_ != ControlScheme::Mouse || touchinput::IsTouchMode();
    if (!p1UsesRoomState)
    {
        p1HasRoom = FindRoomAtPosition(player_->GetPosition(), p1Col, p1Row);
    }
    else
    {
        p1Col = p1Move_.roomCol;
        p1Row = p1Move_.roomRow;
        p1HasRoom = true;
    }

    if (player2_ != nullptr)
    {
        p2Col = p2Move_.roomCol;
        p2Row = p2Move_.roomRow;
        p2HasRoom = true;
    }

    const bool shared = p1HasRoom && p2HasRoom && p1Col == p2Col && p1Row == p2Row;
    const float offset = kSharedRoomOffset * levelScale_;

    if (p1UsesRoomState && p1HasRoom && !p1Move_.animating)
    {
        Vector2 rest = GetRoomCenter(p1Col, p1Row);
        if (shared) rest.x -= offset;
        player_->SetPosition(rest);
    }
    if (p2HasRoom && !p2Move_.animating)
    {
        Vector2 rest = GetRoomCenter(p2Col, p2Row);
        if (shared) rest.x += offset;
        player2_->SetPosition(rest);
    }
}

bool Game::UpdateTouchControls()
{
    const touchinput::State touch = touchinput::ReadState();
    const float dt = std::min(GetFrameTime(), 0.05f);
    bool tap = false;

    touchFeedback_ = std::max(0.0f, touchFeedback_ - dt * 2.5f);

    if (touch.tapSerial > touchLastTapSerial_)
    {
        tap = true;
        touchLastTapSerial_ = touch.tapSerial;
    }
    else if (touch.tapSerial < touchLastTapSerial_)
    {
        touchLastTapSerial_ = touch.tapSerial;
    }

    if (touch.swipeSerial > touchLastSwipeSerial_)
    {
        touchLastSwipeSerial_ = touch.swipeSerial;
        touchDirX_ = touch.swipeDirX;
        touchDirY_ = touch.swipeDirY;
        touchFeedback_ = 1.0f;
        if (!p1Move_.animating && (touchDirX_ != 0 || touchDirY_ != 0))
        {
            // Horizontal screen swipe moves along room columns (left/right),
            // vertical screen swipe moves along room rows (up/down).
            const int deltaCol = touchDirY_;
            const int deltaRow = touchDirX_;
            TryStartRoomMove(player_, p1Move_, deltaCol, deltaRow);
        }
    }
    else if (touch.swipeSerial < touchLastSwipeSerial_)
    {
        touchLastSwipeSerial_ = touch.swipeSerial;
    }

    if (touch.active)
    {
        if (touchId_ != touch.id)
        {
            touchId_ = touch.id;
            touchDown_ = true;
            touchStart_ = touch.start;
        }
        touchCurrent_ = touch.current;
    }
    else
    {
        touchDown_ = false;
        touchId_ = -1;
    }

    return tap;
}

void Game::ClearTouchState()
{
    touchDown_ = false;
    touchId_ = -1;
    touchFeedback_ = 0.0f;
}

void Game::UpdateBonuses()
{
    const float dt = GetFrameTime();
    if (openBonusActive_)
    {
        openBonusTime_ -= dt;
        if (openBonusTime_ <= 0.0f)
        {
            openBonusTime_ = 0.0f;
            openBonusActive_ = false;
            for (int c = 0; c < density_; c++)
            {
                for (int r = 0; r < density_; r++)
                {
                    vrooms_.at(c).at(r).SetDoorsOpenOverride(false);
                }
            }
        }
    }

    if (colorBonusActive_)
    {
        colorBonusTime_ -= dt;
        if (colorBonusTime_ <= 0.0f)
        {
            colorBonusTime_ = 0.0f;
            colorBonusActive_ = false;
            for (int c = 0; c < density_; c++)
            {
                for (int r = 0; r < density_; r++)
                {
                    vrooms_.at(c).at(r).SetColorOverride(-1);
                }
            }
        }
    }
}

void Game::CollectBonuses()
{
    if (!bonusesEnabled_ || !playerInitialized_) return;
    const float reach = PlayerRadius() + (cRoom::kBonusRadius * 2.0f * levelScale_);
    auto touches = [&](const Player *player, Vector2 center) {
        if (player == nullptr) return false;
        // Only living players can collect bonuses; minotaurs never do.
        if (player == player_ && !p1Alive_) return false;
        if (player == player2_ && !p2Alive_) return false;
        const Vector2 pos = player->GetPosition();
        const float dx = pos.x - center.x;
        const float dy = pos.y - center.y;
        return (dx * dx) + (dy * dy) <= reach * reach;
    };

    for (int c = 0; c < density_; c++)
    {
        for (int r = 0; r < density_; r++)
        {
            cRoom &room = vrooms_.at(c).at(r);
            const RoomBonus bonus = room.GetBonus();
            if (bonus == RoomBonus::None) continue;
            const Vector2 center = GetRoomCenter(c, r);
            if (!touches(player_, center) && !touches(player2_, center)) continue;

            if (bonus == RoomBonus::Smiley)
            {
                room.SetBonus(RoomBonus::None);
                openBonusActive_ = true;
                openBonusTime_ = kBonusDuration;
                for (int bc = 0; bc < density_; bc++)
                {
                    for (int br = 0; br < density_; br++)
                    {
                        vrooms_.at(bc).at(br).SetDoorsOpenOverride(true);
                    }
                }
            }
            else if (bonus == RoomBonus::X)
            {
                room.SetBonus(RoomBonus::None);
                colorBonusColor_ = room.GetBaseColorIndex();
                colorBonusActive_ = true;
                colorBonusTime_ = kBonusDuration;
                for (int bc = 0; bc < density_; bc++)
                {
                    for (int br = 0; br < density_; br++)
                    {
                        vrooms_.at(bc).at(br).SetColorOverride(colorBonusColor_);
                    }
                }
            }
        }
    }
}

void Game::SpawnMinotaurs()
{
    minotaurs_.clear();
    if (minotaurCount_ <= 0) return;
    const int total = density_ * density_;
    if (total <= 0) return;

    const int p1Index = (spawnCol_ * density_) + spawnRow_;
    const int p2Index = (player2_ != nullptr)
        ? ((p2Move_.roomCol * density_) + p2Move_.roomRow)
        : -1;

    // Minotaurs start away from both players and from the star.
    std::vector<int> pool;
    pool.reserve(static_cast<size_t>(total));
    for (int c = 0; c < density_; c++)
    {
        for (int r = 0; r < density_; r++)
        {
            const int idx = (c * density_) + r;
            if (idx == p1Index || idx == p2Index) continue;
            if (vrooms_.at(c).at(r).HasStar()) continue;
            pool.push_back(idx);
        }
    }
    if (pool.empty())
    {
        for (int c = 0; c < density_; c++)
        {
            for (int r = 0; r < density_; r++)
            {
                const int idx = (c * density_) + r;
                if (idx == p1Index) continue;
                if (player2_ != nullptr && idx == p2Index) continue;
                pool.push_back(idx);
            }
        }
    }
    if (pool.empty())
    {
        for (int i = 0; i < total; i++) pool.push_back(i);
    }
    std::shuffle(pool.begin(), pool.end(), rng_);

    for (int i = 0; i < minotaurCount_ && !pool.empty(); i++)
    {
        const int idx = pool[static_cast<size_t>(i) % pool.size()];
        Minotaur minotaur;
        minotaur.roomCol = idx / density_;
        minotaur.roomRow = idx % density_;
        minotaur.from = GetRoomCenter(minotaur.roomCol, minotaur.roomRow);
        minotaur.position = minotaur.from;
        minotaur.moving = false;
        minotaur.waitTimer = 0.0f;
        if (!ChooseMinotaurTarget(minotaur))
        {
            minotaur.waitTimer = 0.25f;
        }
        minotaurs_.push_back(minotaur);
    }
}

bool Game::IsMinotaurPassageOpen(int fromCol, int fromRow, int toCol, int toRow) const
{
    if (fromCol < 0 || fromCol >= density_ || fromRow < 0 || fromRow >= density_ ||
        toCol < 0 || toCol >= density_ || toRow < 0 || toRow >= density_)
    {
        return false;
    }

    // Side order matches room masks: 0=N, 1=E, 2=S, 3=W.
    const int dCol = toCol - fromCol;
    const int dRow = toRow - fromRow;
    int side = -1;
    if (dCol == -1 && dRow == 0) side = 0;
    else if (dCol == 0 && dRow == 1) side = 1;
    else if (dCol == 1 && dRow == 0) side = 2;
    else if (dCol == 0 && dRow == -1) side = 3;
    if (side < 0) return false;

    const cRoom &current = vrooms_.at(fromCol).at(fromRow);
    const cRoom &next = vrooms_.at(toCol).at(toRow);
    // While a room is animating its rotation, its openings are moving and
    // cannot be crossed safely.
    if (current.IsRotating() || next.IsRotating()) return false;

    // Same wall rules as the players: both rooms need matching open doors
    // (unless the ":)" bonus currently opens every wall).
    if (openBonusActive_) return true;

    const int curMask = levelgen::RotateMask(current.GetDoorMask(), current.GetRotationSteps());
    const int nextMask = levelgen::RotateMask(next.GetDoorMask(), next.GetRotationSteps());
    const int opposite = (side + 2) & 3;
    if ((curMask & (1 << side)) == 0) return false;
    if ((nextMask & (1 << opposite)) == 0) return false;
    return true;
}

bool Game::ChooseMinotaurTarget(Minotaur &minotaur)
{
    static const int kDCol[4] = { -1, 0, 1, 0 };
    static const int kDRow[4] = { 0, 1, 0, -1 };

    int options[4][2];
    int optionCount = 0;
    for (int side = 0; side < 4; side++)
    {
        const int nc = minotaur.roomCol + kDCol[side];
        const int nr = minotaur.roomRow + kDRow[side];
        if (!IsMinotaurPassageOpen(minotaur.roomCol, minotaur.roomRow, nc, nr)) continue;
        options[optionCount][0] = nc;
        options[optionCount][1] = nr;
        optionCount++;
    }
    if (optionCount == 0)
    {
        minotaur.moving = false;
        return false;
    }
    const int choice = static_cast<int>(rng_() % optionCount);
    minotaur.targetCol = options[choice][0];
    minotaur.targetRow = options[choice][1];
    minotaur.to = GetRoomCenter(minotaur.targetCol, minotaur.targetRow);
    minotaur.progress = 0.0f;
    minotaur.moving = true;
    return true;
}

void Game::UpdateMinotaurs()
{
    if (minotaurs_.empty()) return;
    const float dt = std::min(GetFrameTime(), 0.1f);
    for (auto &minotaur : minotaurs_)
    {
        float remaining = dt;
        if (!minotaur.moving)
        {
            minotaur.waitTimer -= remaining;
            if (minotaur.waitTimer > 0.0f) continue;
            minotaur.waitTimer = 0.0f;
            if (!ChooseMinotaurTarget(minotaur))
            {
                minotaur.waitTimer = 0.25f;
                continue;
            }
            remaining = 0.0f;
        }

        // Re-check the passage every frame: if the rooms were rotated or the
        // ":)" bonus expired after the minotaur started walking, the wall may
        // now be closed. In that case abort and stay in the source room.
        if (minotaur.moving &&
            !IsMinotaurPassageOpen(minotaur.roomCol, minotaur.roomRow,
                                   minotaur.targetCol, minotaur.targetRow))
        {
            minotaur.moving = false;
            minotaur.progress = 0.0f;
            minotaur.position = minotaur.from;
            minotaur.waitTimer = 0.25f;
            continue;
        }

        while (minotaur.moving && remaining > 0.0f)
        {
            const float needed = (1.0f - minotaur.progress) * kMinotaurSecondsPerRoom;
            if (remaining < needed && needed > 0.0f)
            {
                minotaur.progress += remaining / kMinotaurSecondsPerRoom;
                remaining = 0.0f;
            }
            else
            {
                remaining -= std::max(needed, 0.0f);
                minotaur.roomCol = minotaur.targetCol;
                minotaur.roomRow = minotaur.targetRow;
                minotaur.from = minotaur.to;
                minotaur.position = minotaur.to;
                if (!ChooseMinotaurTarget(minotaur))
                {
                    minotaur.moving = false;
                    minotaur.waitTimer = 0.25f;
                    break;
                }
            }
        }

        // Constant-speed (linear) slow movement between room centers.
        if (minotaur.moving)
        {
            minotaur.position.x = minotaur.from.x + (minotaur.to.x - minotaur.from.x) * minotaur.progress;
            minotaur.position.y = minotaur.from.y + (minotaur.to.y - minotaur.from.y) * minotaur.progress;
        }
        else
        {
            minotaur.position = minotaur.from;
        }
    }
}

bool Game::MinotaurTouchesPlayer(const Player *player) const
{
    if (player == nullptr) return false;
    const Vector2 position = player->GetPosition();
    const float reach = (Player::kRadius + kMinotaurRadius) * levelScale_;
    const float reachSq = reach * reach;
    for (const auto &minotaur : minotaurs_)
    {
        const float dx = position.x - minotaur.position.x;
        const float dy = position.y - minotaur.position.y;
        if ((dx * dx) + (dy * dy) <= reachSq)
        {
            return true;
        }
    }
    return false;
}

void Game::DrawMinotaurs() const
{
    for (const auto &minotaur : minotaurs_)
    {
        const Vector2 p = minotaur.position;
        const float r = kMinotaurRadius * levelScale_;
        const Color hornColor = { 255, 140, 30, 255 };
        const Color faceColor = { 150, 25, 55, 255 };
        const Color eyeColor = { 255, 235, 120, 255 };

        auto drawTriangleBothWays = [&](Vector2 a, Vector2 b, Vector2 c, Color color) {
            DrawTriangle(a, b, c, color);
            DrawTriangle(a, c, b, color);
        };

        // Devil horns.
        drawTriangleBothWays({ p.x - r * 0.78f, p.y - r * 0.40f },
                             { p.x - r * 0.98f, p.y - r * 1.34f },
                             { p.x - r * 0.24f, p.y - r * 0.82f }, hornColor);
        drawTriangleBothWays({ p.x + r * 0.78f, p.y - r * 0.40f },
                             { p.x + r * 0.98f, p.y - r * 1.34f },
                             { p.x + r * 0.24f, p.y - r * 0.82f }, hornColor);

        // Face with a dark outline.
        DrawCircleV({ p.x + 1.5f * levelScale_, p.y + 2.0f * levelScale_ }, r + 2.5f * levelScale_, BLACK);
        DrawCircleV(p, r, faceColor);

        // Angry slanted eyes.
        DrawCircleV({ p.x - r * 0.36f, p.y - r * 0.16f }, r * 0.24f, eyeColor);
        DrawCircleV({ p.x + r * 0.36f, p.y - r * 0.16f }, r * 0.24f, eyeColor);
        DrawCircleV({ p.x - r * 0.32f, p.y - r * 0.12f }, r * 0.10f, BLACK);
        DrawCircleV({ p.x + r * 0.32f, p.y - r * 0.12f }, r * 0.10f, BLACK);
        DrawLineEx({ p.x - r * 0.68f, p.y - r * 0.50f },
                   { p.x - r * 0.14f, p.y - r * 0.34f }, 2.5f * levelScale_, BLACK);
        DrawLineEx({ p.x + r * 0.68f, p.y - r * 0.50f },
                   { p.x + r * 0.14f, p.y - r * 0.34f }, 2.5f * levelScale_, BLACK);

        // Grin with two small fangs.
        DrawEllipse(static_cast<int>(p.x), static_cast<int>(p.y + r * 0.42f),
                    r * 0.46f, r * 0.20f, BLACK);
        drawTriangleBothWays({ p.x - r * 0.28f, p.y + r * 0.32f },
                             { p.x - r * 0.14f, p.y + r * 0.54f },
                             { p.x - r * 0.04f, p.y + r * 0.32f }, WHITE);
        drawTriangleBothWays({ p.x + r * 0.28f, p.y + r * 0.32f },
                             { p.x + r * 0.14f, p.y + r * 0.54f },
                             { p.x + r * 0.04f, p.y + r * 0.32f }, WHITE);
    }
}

void Game::Update()
{
    const bool canControl = !clientMode_ && inputEnabled_ && !won_ && !lost_;
    if (!canControl)
    {
        ClearTouchState();
    }

    // Regenerating the level is only allowed in FREE mode (never in timed modes).
    auto p2UsesKey = [&](int key) {
        return player2_ != nullptr && !remoteP2_ &&
               (p2Keys_.up == key || p2Keys_.down == key ||
                p2Keys_.left == key || p2Keys_.right == key);
    };
    bool regenerate = false;
    if (canControl && mode_ == GameMode::Free)
    {
        regenerate = IsMouseButtonPressed(MOUSE_BUTTON_RIGHT);
        if (IsKeyPressed(KEY_Q) && density_ < kMaxSize && !p2UsesKey(KEY_Q))
        {
            density_++;
            regenerate = true;
        }
        if (IsKeyPressed(KEY_W) && density_ > kMinSize)
        {
            // W is also the default second-player Up key, so only resize when
            // no second player is using that key for movement.
            if (!p2UsesKey(KEY_W))
            {
                density_--;
                regenerate = true;
            }
        }
    }

    if (regenerate)
    {
        RegenerateLevel();
    }
    else if (!clientMode_ && !playerInitialized_)
    {
        RegenerateLevel();
    }
    else if (canControl)
    {
        UpdateBonuses();

        bool touchTap = false;
        if (control_ == ControlScheme::Mouse)
        {
            if (touchinput::IsTouchMode())
            {
                if (p1Move_.animating)
                {
                    UpdateKeyboardMove(player_, p1Move_);
                }
                touchTap = UpdateTouchControls();
            }
            else
            {
                if (skipMouseFrame_)
                {
                    skipMouseFrame_ = false;
                }
                else
                {
                    // Move the player toward the mouse and resolve collisions with room walls.
                    const Vector2 target = vdisplay::MousePosition();
                    Vector2 current = player_->GetPosition();
                    const Vector2 delta = { target.x - current.x, target.y - current.y };
                    const float distance = sqrtf(delta.x * delta.x + delta.y * delta.y);
                    const float stepSize = 4.0f;
                    int steps = static_cast<int>(ceilf(distance / stepSize));
                    if (steps < 1) steps = 1;
                    if (steps > 512) steps = 512;

                    for (int i = 0; i < steps; i++)
                    {
                        current.x += delta.x / steps;
                        current.y += delta.y / steps;
                        ResolvePlayerCollisions(current);
                    }
                    player_->SetPosition(current);
                }
            }
        }
        else
        {
            // Keyboard: one key press = hop to the adjacent room over 10 frames.
            UpdatePlayerKeyboard(player_, p1Move_, p1Keys_);
        }

        if (player2_ != nullptr && !remoteP2_)
        {
            // Second player always moves room-to-room using their configured keys.
            // In online host mode P2 is driven by network actions instead.
            UpdatePlayerKeyboard(player2_, p2Move_, p2Keys_);
        }

        UpdateCoopPositions();

        // Rotate rooms by color: each player has their own rotate key
        // (in mouse mode P1 also rotates with the left mouse button).
        bool rotateP1 = false;
        bool rotateP2 = false;
        if (control_ == ControlScheme::Mouse)
        {
            if (touchinput::IsTouchMode())
            {
                if (!p1Move_.animating && touchTap) rotateP1 = true;
            }
            else if (!p1Move_.animating && IsMouseButtonPressed(MOUSE_BUTTON_LEFT))
            {
                rotateP1 = true;
            }
            if (player2_ != nullptr && !remoteP2_ && !p2Move_.animating && IsKeyPressed(p2Keys_.rotate)) rotateP2 = true;
        }
        else
        {
            if (!p1Move_.animating && IsKeyPressed(p1Keys_.rotate)) rotateP1 = true;
            if (player2_ != nullptr && !remoteP2_ && !p2Move_.animating && IsKeyPressed(p2Keys_.rotate)) rotateP2 = true;
        }

        if (rotateP1 || rotateP2)
        {
            bool colors[7] = { false, false, false, false, false, false, false };
            int col = -1;
            int row = -1;
            if (rotateP1 && FindRoomAtPosition(player_->GetPosition(), col, row))
            {
                colors[vrooms_.at(col).at(row).GetColorIndex() % 7] = true;
            }
            if (rotateP2 && FindRoomAtPosition(player2_->GetPosition(), col, row))
            {
                colors[vrooms_.at(col).at(row).GetColorIndex() % 7] = true;
            }
            for (int color = 0; color < 7; color++)
            {
                if (colors[color]) RotateColor(color);
            }
        }

        CollectBonuses();

        UpdateMinotaurs();
        const bool p1Hit = p1Alive_ && MinotaurTouchesPlayer(player_);
        const bool p2Hit = player2_ != nullptr && p2Alive_ && MinotaurTouchesPlayer(player2_);
        if (p1Hit) p1Alive_ = false;
        if (p2Hit) p2Alive_ = false;
        if ((p1Hit || p2Hit) && !won_ && !lost_)
        {
            if (player2_ == nullptr)
            {
                // Single player: touching the minotaur is immediate game over.
                lost_ = true;
                winner_ = 0;
            }
            else if (p1Alive_ && !p2Alive_)
            {
                // The living player wins when the other dies.
                won_ = true;
                winner_ = 1;
            }
            else if (p2Alive_ && !p1Alive_)
            {
                won_ = true;
                winner_ = 2;
            }
            else
            {
                // Both players died in the same frame.
                lost_ = true;
                winner_ = 0;
            }
        }

        if (!won_ && !lost_)
        {
            const bool p1Star = p1Alive_ && IsPlayerAtStar(player_);
            const bool p2Star = player2_ != nullptr && p2Alive_ && IsPlayerAtStar(player2_);
            if (p1Star)
            {
                won_ = true;
                winner_ = 1;
            }
            else if (p2Star)
            {
                won_ = true;
                winner_ = 2;
            }
        }
    }

    rlPushMatrix();
    //TRS
    rlTranslatef(world_center_.x, world_center_.y, 0); //Center of the window
    #ifndef NDEBUG
        DrawCircle(0, 0, 50, WHITE);
        DrawCross(0, 0);
    #endif
    rlScalef(levelScale_, levelScale_, 1.0f);
    for (int c = 0; c < density_; c++)
    {
        for (int r = 0; r < density_; r++)
        {
            vrooms_.at(c).at(r).Update();
            vrooms_.at(c).at(r).Draw(grid_.at(c).at(r).x, grid_.at(c).at(r).y);
            //DEBUG
            #ifndef NDEBUG
                debug_string_ = "x: " + to_string(grid_.at(c).at(r).x) + "\n" + "y: " + to_string(grid_.at(c).at(r).y) + "\n";
            #endif
            DrawText(debug_string_.c_str(),
                     grid_.at(c).at(r).x,
                     grid_.at(c).at(r).y,
                     20, WHITE);
        }
    }
    rlPopMatrix();

    DrawMinotaurs();
}

Game::~Game()
{
    //std::cout<<"Game closed\n";
};

void Game::SetViewportSize(int screenWidth, int screenHeight)
{
    if (screenWidth == screen_width_ && screenHeight == screen_height_) return;
    const Vector2 oldCenter = world_center_;
    const float oldScale = levelScale_;

    int p1Col = -1, p1Row = -1, p2Col = -1, p2Row = -1;
    bool p1HasRoom = player_ != nullptr && FindRoomAtPosition(player_->GetPosition(), p1Col, p1Row);
    bool p2HasRoom = player2_ != nullptr && FindRoomAtPosition(player2_->GetPosition(), p2Col, p2Row);

    screen_width_ = screenWidth;
    screen_height_ = screenHeight;
    world_center_.x = screenWidth / 2.0f;
    world_center_.y = screenHeight / 2.0f;
    RebuildGrid();

    if (fabsf(levelScale_ - oldScale) > 0.0001f)
    {
        // Different fit scale (unusual): re-anchor players to their rooms.
        if (p1HasRoom)
        {
            const Vector2 center = GetRoomCenter(p1Col, p1Row);
            player_->SetPosition(center);
            p1Move_.from = center;
            p1Move_.to = center;
            p1Move_.roomCol = p1Col;
            p1Move_.roomRow = p1Row;
            p1Move_.animating = false;
        }
        if (p2HasRoom)
        {
            const Vector2 center = GetRoomCenter(p2Col, p2Row);
            player2_->SetPosition(center);
            p2Move_.from = center;
            p2Move_.to = center;
            p2Move_.roomCol = p2Col;
            p2Move_.roomRow = p2Row;
            p2Move_.animating = false;
        }
        // Minotaurs keep their previous relative offsets scaled to the new size.
        for (auto &minotaur : minotaurs_)
        {
            minotaur.position = {
                world_center_.x + (minotaur.position.x - oldCenter.x) * (levelScale_ / oldScale),
                world_center_.y + (minotaur.position.y - oldCenter.y) * (levelScale_ / oldScale)
            };
            minotaur.from = minotaur.position;
            minotaur.to = minotaur.position;
            minotaur.moving = false;
        }
    }
    else
    {
        // Same board scale (portrait <-> landscape): shift everything with the
        // board so the whole level rotates around the new screen center.
        const Vector2 delta = { world_center_.x - oldCenter.x, world_center_.y - oldCenter.y };
        auto shift = [&](Vector2 &point) {
            point.x += delta.x;
            point.y += delta.y;
        };
        auto shiftMove = [&](MoveState &move) {
            shift(move.from);
            shift(move.to);
        };
        if (player_ != nullptr)
        {
            Vector2 pos = player_->GetPosition();
            shift(pos);
            player_->SetPosition(pos);
        }
        if (player2_ != nullptr)
        {
            Vector2 pos = player2_->GetPosition();
            shift(pos);
            player2_->SetPosition(pos);
        }
        shiftMove(p1Move_);
        shiftMove(p2Move_);
        for (auto &minotaur : minotaurs_)
        {
            shift(minotaur.position);
            shift(minotaur.from);
            shift(minotaur.to);
        }
        touchStart_.x += delta.x;
        touchStart_.y += delta.y;
        touchCurrent_.x += delta.x;
        touchCurrent_.y += delta.y;
    }
}

bool Game::IsTouchGestureActive() const
{
    return touchDown_;
}

bool Game::IsTouchDragging() const
{
    return touchFeedback_ > 0.0f;
}

float Game::GetTouchFeedback() const
{
    return touchFeedback_;
}

Vector2 Game::GetTouchStart() const
{
    return touchStart_;
}

Vector2 Game::GetTouchCurrent() const
{
    return touchCurrent_;
}

int Game::GetTouchDirectionX() const
{
    return touchDirX_;
}

int Game::GetTouchDirectionY() const
{
    return touchDirY_;
}


void DrawCross(float x_position, float y_position)
{
    DrawLine(-10,0,10,0,WHITE);
    DrawLine(0,-10,0,10,WHITE);
}
