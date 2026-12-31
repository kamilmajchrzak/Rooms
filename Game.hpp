#ifndef __GAME_HPP__
#define __GAME_HPP__

#include <vector>
#include <map>
#include <random>
#include <raylib.h>
#include "Room.hpp"
#include "Player.hpp"
#include "LevelGenerator.hpp"
#include "Net.hpp"

enum class ControlScheme {
    Mouse = 0,
    Keyboard = 1
};

enum class GameMode {
    Free = 0,
    TimeAttack = 1,
    Sprint = 2
};

struct KeyBindings {
    int up = KEY_UP;
    int down = KEY_DOWN;
    int left = KEY_LEFT;
    int right = KEY_RIGHT;
    int rotate = KEY_SPACE;
};

inline KeyBindings DefaultPlayer1Keys() {
    return KeyBindings{ KEY_UP, KEY_DOWN, KEY_LEFT, KEY_RIGHT, KEY_SPACE };
}

inline KeyBindings DefaultPlayer2Keys() {
    return KeyBindings{ KEY_W, KEY_S, KEY_A, KEY_D, KEY_E };
}

class Game
{
    private:
        static constexpr int kMinSize = 3;
        static constexpr int kMaxSize = 10;
        static constexpr int kMoveFrames = 10;
        static constexpr float kBonusDuration = 3.0f;
        static constexpr float kSharedRoomOffset = 14.0f;
        static constexpr int kMaxMinotaurs = 5;
        static constexpr float kMinotaurRadius = 19.0f;
        static constexpr float kMinotaurSecondsPerRoom = 2.8f;

        struct MoveState {
            int roomCol = 0;
            int roomRow = 0;
            bool animating = false;
            int frame = 0;
            Vector2 from = { 0.0f, 0.0f };
            Vector2 to = { 0.0f, 0.0f };
        };

        struct Minotaur {
            int roomCol = 0;
            int roomRow = 0;
            int targetCol = 0;
            int targetRow = 0;
            Vector2 from = { 0.0f, 0.0f };
            Vector2 to = { 0.0f, 0.0f };
            Vector2 position = { 0.0f, 0.0f };
            float progress = 0.0f;
            bool moving = false;
            float waitTimer = 0.0f;
        };

        cRoom room_;
        int density_;
        int gap_;
        int screen_height_, screen_width_;
        int all_rooms_width_, all_rooms_height_;
        Vector2 world_center_;
        std::string debug_string_;
        Vector2 position_;
        std::vector<std::vector<Vector2>> grid_;
        std::vector<std::vector<cRoom>> vrooms_;
        Player *player_;
        Player *player2_;
        KeyBindings p1Keys_;
        KeyBindings p2Keys_;
        levelgen::Difficulty difficulty_;
        ControlScheme control_;
        GameMode mode_;
        std::mt19937 rng_;
        bool playerInitialized_ = false;
        bool skipMouseFrame_ = false;
        bool won_ = false;
        bool lost_ = false;
        int winner_ = 0; // 0 = none, 1 = player 1, 2 = player 2
        bool p1Alive_ = true;
        bool p2Alive_ = true;
        bool twinStart_ = true;
        int minotaurCount_ = 0;
        bool bonusesEnabled_ = true;
        int colorCount_ = 7;
        std::vector<Minotaur> minotaurs_;
        bool inputEnabled_ = true;
        bool timerResetRequested_ = false;
        bool clientMode_ = false;
        bool remoteP2_ = false;
        int spawnCol_ = 0;
        int spawnRow_ = 0;
        MoveState p1Move_;
        MoveState p2Move_;
        int bonusSmileyIndex_ = -1;
        int bonusXIndex_ = -1;
        uint32_t lastSnapshotRoundId_ = 0;
        bool hasSnapshotRound_ = false;
        bool openBonusActive_ = false;
        float openBonusTime_ = 0.0f;
        bool colorBonusActive_ = false;
        float colorBonusTime_ = 0.0f;
        int colorBonusColor_ = 0;
        float levelScale_ = 1.0f;
        // Touch gesture state (web/mobile): one quick swipe flick makes one
        // discrete move in a cardinal direction (like an arrow key), and a tap
        // rotates the current room color.
        bool touchDown_ = false;
        int touchId_ = -1;
        int touchDirX_ = 0;
        int touchDirY_ = 0;
        int touchLastTapSerial_ = 0;
        int touchLastSwipeSerial_ = 0;
        float touchFeedback_ = 0.0f;
        Vector2 touchStart_ = { 0.0f, 0.0f };
        Vector2 touchCurrent_ = { 0.0f, 0.0f };
        bool UpdateTouchControls();
        void ClearTouchState();
        void RebuildGrid();
        void ResizeLevel(int newDensity);
        float PlayerRadius() const;
        Vector2 GetRoomCenter(int c, int r) const;
        void ResolvePlayerCollisions(Vector2 &position) const;
        void SpawnPlayerInRoom(int roomIndex);
        void AssignBonusPositions(levelgen::LevelSpec &spec);
        bool IsPlayerAtStar(const Player *player) const;
        bool IsStarCollision() const;
        bool FindRoomAtPosition(Vector2 position, int &outCol, int &outRow) const;
        void RotateColor(int colorIndex);
        void RotateColorAtPlayer(const Player *player);
        void TryStartRoomMove(Player *player, MoveState &move, int deltaCol, int deltaRow);
        void UpdateKeyboardMove(Player *player, MoveState &move);
        void UpdatePlayerKeyboard(Player *player, MoveState &move, const KeyBindings &keys);
        void UpdateCoopPositions();
        void ClearBonusEffects();
        void UpdateBonuses();
        void CollectBonuses();
        void SpawnMinotaurs();
        bool IsMinotaurPassageOpen(int fromCol, int fromRow, int toCol, int toRow) const;
        bool ChooseMinotaurTarget(Minotaur &minotaur);
        void UpdateMinotaurs();
        bool MinotaurTouchesPlayer(const Player *player) const;
        void DrawMinotaurs() const;
    public:
        Game();
        Game(int density, int screenWidth, int screenHeight, Player *player,
             levelgen::Difficulty difficulty = levelgen::Difficulty::Easy,
             ControlScheme control = ControlScheme::Mouse,
             GameMode mode = GameMode::Sprint,
             const KeyBindings &p1Keys = DefaultPlayer1Keys(),
             const KeyBindings &p2Keys = DefaultPlayer2Keys(),
             Player *player2 = nullptr,
             bool twinStart = true,
             int minotaurCount = 0,
             bool bonusesEnabled = true,
             int colorCount = 7);
        Game(const levelgen::LevelSpec &spec, int screenWidth, int screenHeight, Player *player,
             levelgen::Difficulty difficulty = levelgen::Difficulty::Easy,
             ControlScheme control = ControlScheme::Mouse,
             GameMode mode = GameMode::Sprint,
             const KeyBindings &p1Keys = DefaultPlayer1Keys(),
             const KeyBindings &p2Keys = DefaultPlayer2Keys(),
             Player *player2 = nullptr,
             bool twinStart = true,
             int minotaurCount = 0,
             bool bonusesEnabled = true,
             int colorCount = 7);
        // Client-side view constructed from the first authoritative snapshot.
        Game(const OnlineSnapshot &snapshot, int screenWidth, int screenHeight,
             Player *player, Player *player2,
             const KeyBindings &p2Keys = DefaultPlayer2Keys());
        ~Game();
        void Update();
        void RegenerateLevel();
        levelgen::LevelSpec GetLevelSpec() const;
        void SetInputEnabled(bool enabled);
        void SetRemotePlayer2(bool enabled);
        bool IsRemotePlayer2() const;
        void ApplyRemoteAction(int action);
        OnlineSnapshot BuildSnapshot(uint32_t roundId) const;
        void ApplyNetworkSnapshot(const OnlineSnapshot &snapshot);
        bool IsNetworkClient() const;
        bool IsWon() const;
        bool IsLost() const;
        int GetWinner() const;
        bool IsPlayer1Alive() const;
        bool IsPlayer2Alive() const;
        bool ConsumeTimerReset();
        int GetSize() const;
        levelgen::Difficulty GetDifficulty() const;
        ControlScheme GetControl() const;
        GameMode GetMode() const;
        bool HasSecondPlayer() const;
        bool HasBonusesEnabled() const;
        int GetColorCount() const;
        bool HasOpenBonus() const;
        float OpenBonusTimeLeft() const;
        bool HasColorBonus() const;
        float ColorBonusTimeLeft() const;
        void SetViewportSize(int screenWidth, int screenHeight);
        bool IsTouchGestureActive() const;
        bool IsTouchDragging() const;
        float GetTouchFeedback() const;
        Vector2 GetTouchStart() const;
        Vector2 GetTouchCurrent() const;
        int GetTouchDirectionX() const;
        int GetTouchDirectionY() const;
};

//Helpers
void DrawCross(float x_position, float y_position);

#endif
