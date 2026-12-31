#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstring>
#include <ctime>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <memory>
#include <optional>
#include <random>
#include <string>
#include <vector>
#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include "Room.hpp"
#include "Game.hpp"
#include "Player.hpp"
#include "LevelGenerator.hpp"
#include "LevelFile.hpp"
#include "Net.hpp"
#include "VirtualDisplay.hpp"
#include "WebPlatform.hpp"
#include "GameCursor.hpp"

using namespace std;

namespace {

constexpr int kMinSize = 3;
constexpr int kMaxSize = 10;
constexpr int kDifficultyCount = 3;
const char *kDifficultyLabels[kDifficultyCount] = { "EASY", "MEDIUM", "HARD" };

constexpr int kControlCount = 2;
const char *kControlLabels[kControlCount] = { "MOUSE", "KEYBOARD (KEYS IN OPTIONS)" };

constexpr int kModeCount = 3;
const char *kModeLabels[kModeCount] = { "FREE", "TIME ATTACK", "SPRINT" };

constexpr int kTimeAttackCount = 3;
const int kTimeAttackOptions[kTimeAttackCount] = { 60, 30, 15 };

constexpr int kMaxMinotaurs = 5;
constexpr int kMaxRoomColors = 7;

struct ResolutionOption {
    int width;
    int height;
    const char *label;
};

constexpr int kResolutionCount = 8;
const ResolutionOption kResolutions[kResolutionCount] = {
    { 1280, 720,  "1280 x 720" },
    { 1366, 768,  "1366 x 768" },
    { 1600, 900,  "1600 x 900" },
    { 1920, 1080, "1920 x 1080" },
    { 1920, 1200, "1920 x 1200" },
    { 2560, 1440, "2560 x 1440" },
    { 2560, 1600, "2560 x 1600" },
    { 3840, 2160, "3840 x 2160" },
};
constexpr int kDefaultResolutionIndex = 3; // 1920 x 1080

void InitBestTimes(double bestTimes[kMaxSize + 1][kDifficultyCount]) {
    for (int s = 0; s <= kMaxSize; s++) {
        for (int d = 0; d < kDifficultyCount; d++) {
            bestTimes[s][d] = -1.0;
        }
    }
}

std::filesystem::path BestTimesPath() {
#ifdef __EMSCRIPTEN__
    return levelio::GameDirectory() / "best_times.txt";
#else
    return std::filesystem::path("best_times.txt");
#endif
}

void LoadBestTimes(double bestTimes[kMaxSize + 1][kDifficultyCount]) {
    InitBestTimes(bestTimes);
    std::ifstream in(BestTimesPath());
    int size = 0;
    int diff = 0;
    double time = 0.0;
    while (in >> size >> diff >> time) {
        if (size >= kMinSize && size <= kMaxSize && diff >= 0 && diff < kDifficultyCount) {
            bestTimes[size][diff] = time;
        }
    }
}

void SaveBestTimes(double bestTimes[kMaxSize + 1][kDifficultyCount]) {
    std::ofstream out(BestTimesPath());
    out << std::fixed << std::setprecision(3);
    for (int s = kMinSize; s <= kMaxSize; s++) {
        for (int d = 0; d < kDifficultyCount; d++) {
            if (bestTimes[s][d] >= 0.0) {
                out << s << " " << d << " " << bestTimes[s][d] << "\n";
            }
        }
    }
    out.flush();
    out.close();
    webplatform::SyncPersistence();
}

// Decorative "river of rooms" flowing diagonally (45 degrees) behind the menu.
// Rooms form a regular, level-like grid (even rows and columns, no random
// placement). The whole grid drifts along its diagonal and rooms spontaneously
// rotate by 90/180 degrees. It is rendered into a small render target and
// upscaled with bilinear filtering, so it becomes soft and heavily washed out.
class RoomRiver {
public:
    void Init(int width, int height, float renderScale) {
        width_ = width;
        height_ = height;
        renderScale_ = renderScale;
        rng_.seed(static_cast<unsigned>(time(NULL)) ^ 0x5bd1e995u);
        rooms_.clear();

        spacing_ = kGridSpacing * renderScale_;
        period_ = kGridCount * spacing_;
        flowOffset_ = 0.0f;

        rooms_.reserve(kGridCount * kGridCount);
        for (int row = 0; row < kGridCount; row++) {
            for (int col = 0; col < kGridCount; col++) {
                RiverRoom r;
                r.col = col;
                r.row = row;
                const int quarter = static_cast<int>(rng_() % 4);
                r.angle = quarter * 90.0f;
                r.targetAngle = r.angle;
                r.wait = 0.2f + (rng_() % 300) / 100.0f;
                r.color = static_cast<int>(rng_() % 7);
                r.doors = static_cast<unsigned char>(1 + (rng_() % 15)); // 1..15
                rooms_.push_back(r);
            }
        }
    }

    void Update(float dt) {
        if (dt > 0.05f) dt = 0.05f;

        flowOffset_ += kFlowSpeed * renderScale_ * dt;
        while (flowOffset_ >= period_) flowOffset_ -= period_;
        if (flowOffset_ < 0.0f) flowOffset_ = 0.0f;

        for (auto &r : rooms_) {
            const float diff = r.targetAngle - r.angle;
            if (fabsf(diff) > 0.5f) {
                const float maxStep = 360.0f * dt;
                if (fabsf(diff) <= maxStep) r.angle = r.targetAngle;
                else r.angle += (diff > 0.0f) ? maxStep : -maxStep;
            } else {
                r.angle = r.targetAngle;
                r.wait -= dt;
                if (r.wait <= 0.0f) {
                    const float dir = ((rng_() % 2) == 0) ? 1.0f : -1.0f;
                    const int quarterTurns = 1 + static_cast<int>(rng_() % 2); // 90 or 180 deg
                    r.targetAngle = r.angle + dir * 90.0f * quarterTurns;
                    r.wait = 0.6f + (rng_() % 280) / 100.0f;
                }
            }
        }
    }

    void Draw() const {
        const float cx = width_ * 0.5f;
        const float cy = height_ * 0.5f;
        const float diag = 0.70710678f;
        const float margin = 100.0f * renderScale_;
        static const Color kPalette[7] = { RED, BLUE, GREEN, YELLOW, ORANGE, PURPLE, WHITE };

        for (const auto &r : rooms_) {
            // Regular grid: columns/rows are evenly spaced. Columns wrap along
            // the flow direction, so the pattern moves seamlessly at 45 deg.
            float u = fmodf(r.col * spacing_ + flowOffset_, period_);
            if (u < 0.0f) u += period_;
            const float localU = u - period_ * 0.5f;
            const float v = (r.row - (kGridCount - 1) * 0.5f) * spacing_;

            const float x = cx + (localU + v) * diag;
            const float y = cy + (localU - v) * diag;
            if (x < -margin || x > width_ + margin ||
                y < -margin || y > height_ + margin) continue;

            const Color base = kPalette[r.color % 7];
            const Color wall = { base.r, base.g, base.b, 100 };
            const Color fill = { base.r, base.g, base.b, 20 };

            rlPushMatrix();
            rlTranslatef(x, y, 0.0f);
            rlRotatef(r.angle, 0.0f, 0.0f, 1.0f);
            rlScalef(renderScale_, renderScale_, 1.0f);

            DrawRectangle(-40, -40, 80, 80, fill);

            // Side bits: 0=N, 1=E, 2=S, 3=W (1 = open gap).
            if (r.doors & (1 << 0)) {
                DrawRectangle(-40, -40, 20, 10, wall);
                DrawRectangle(20, -40, 20, 10, wall);
            } else {
                DrawRectangle(-40, -40, 80, 10, wall);
            }
            if (r.doors & (1 << 1)) {
                DrawRectangle(30, -40, 10, 20, wall);
                DrawRectangle(30, 20, 10, 20, wall);
            } else {
                DrawRectangle(30, -40, 10, 80, wall);
            }
            if (r.doors & (1 << 2)) {
                DrawRectangle(-40, 30, 20, 10, wall);
                DrawRectangle(20, 30, 20, 10, wall);
            } else {
                DrawRectangle(-40, 30, 80, 10, wall);
            }
            if (r.doors & (1 << 3)) {
                DrawRectangle(-40, -40, 10, 20, wall);
                DrawRectangle(-40, 20, 10, 20, wall);
            } else {
                DrawRectangle(-40, -40, 10, 80, wall);
            }

            rlPopMatrix();
        }
    }

private:
    struct RiverRoom {
        int col = 0;
        int row = 0;
        float angle = 0.0f;
        float targetAngle = 0.0f;
        float wait = 0.0f;
        int color = 0;
        unsigned char doors = 0;
    };

    static constexpr int kGridCount = 26;
    static constexpr float kGridSpacing = 94.0f; // screen px between room centers
    static constexpr float kFlowSpeed = 90.0f;   // screen px/s along 45 deg

    int width_ = 0;
    int height_ = 0;
    float renderScale_ = 1.0f;
    float spacing_ = 0.0f;
    float period_ = 0.0f;
    float flowOffset_ = 0.0f;
    std::mt19937 rng_;
    std::vector<RiverRoom> rooms_;
};

const char *KeyDisplayName(int key) {
    static const char *letters[26] = {
        "A","B","C","D","E","F","G","H","I","J","K","L","M",
        "N","O","P","Q","R","S","T","U","V","W","X","Y","Z"
    };
    static const char *digits[10] = { "0","1","2","3","4","5","6","7","8","9" };
    if (key >= KEY_A && key <= KEY_Z) return letters[key - KEY_A];
    if (key >= KEY_ZERO && key <= KEY_NINE) return digits[key - KEY_ZERO];
    switch (key) {
        case KEY_UP: return "UP";
        case KEY_DOWN: return "DOWN";
        case KEY_LEFT: return "LEFT";
        case KEY_RIGHT: return "RIGHT";
        case KEY_SPACE: return "SPACE";
        case KEY_ENTER: return "ENTER";
        case KEY_KP_ENTER: return "KP ENTER";
        case KEY_TAB: return "TAB";
        case KEY_BACKSPACE: return "BACKSPACE";
        case KEY_INSERT: return "INSERT";
        case KEY_DELETE: return "DELETE";
        case KEY_PAGE_UP: return "PAGE UP";
        case KEY_PAGE_DOWN: return "PAGE DOWN";
        case KEY_HOME: return "HOME";
        case KEY_END: return "END";
        case KEY_LEFT_SHIFT: return "L SHIFT";
        case KEY_RIGHT_SHIFT: return "R SHIFT";
        case KEY_LEFT_CONTROL: return "L CTRL";
        case KEY_RIGHT_CONTROL: return "R CTRL";
        case KEY_LEFT_ALT: return "L ALT";
        case KEY_RIGHT_ALT: return "R ALT";
        case KEY_APOSTROPHE: return "'";
        case KEY_COMMA: return ",";
        case KEY_MINUS: return "-";
        case KEY_PERIOD: return ".";
        case KEY_SLASH: return "/";
        case KEY_SEMICOLON: return ";";
        case KEY_EQUAL: return "=";
        case KEY_LEFT_BRACKET: return "[";
        case KEY_BACKSLASH: return "\\";
        case KEY_RIGHT_BRACKET: return "]";
        case KEY_GRAVE: return "`";
        default: return "?";
    }
}

Color RainbowColor(float time) {
    const float hue = fmodf(time * 200.0f, 360.0f);
    return ColorFromHSV(hue, 0.85f, 1.0f);
}

bool DrawButton(Rectangle rect, const char *label, bool selected, int fontSize) {
    const Vector2 mouse = vdisplay::MousePosition();
    const bool hover = CheckCollisionPointRec(mouse, rect);

    Color fill = selected ? Color{ 190, 85, 20, 255 }
                          : (hover ? Color{ 95, 64, 42, 255 } : Color{ 62, 42, 28, 250 });
    Color border = selected ? Color{ 255, 210, 130, 255 }
                            : (hover ? Color{ 235, 200, 160, 255 } : Color{ 145, 105, 75, 255 });

    DrawRectangleRec(rect, fill);
    DrawRectangleLinesEx(rect, 3, border);

    const int textWidth = MeasureText(label, fontSize);
    DrawText(label,
             static_cast<int>(rect.x + (rect.width - textWidth) / 2.0f),
             static_cast<int>(rect.y + (rect.height - fontSize) / 2.0f),
             fontSize,
             WHITE);

    return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
}

// Returns: 0 = nothing, 1 = START, 2 = LOAD LEVEL, 3 = OPTIONS, 4 = CLEAR LOADED, 5 = PLAY ONLINE.
int DrawMenu(int screenWidth, int screenHeight,
             int &selectedSize, int &selectedDifficulty,
             int &selectedControl, int &selectedMode, int &selectedTimeAttack,
             const std::string &loadedName, bool &secondPlayerEnabled,
             bool &twinStartEnabled, bool &bonusesEnabled, int &minotaurCount,
             int &roomColorCount,
             double bestTimes[kMaxSize + 1][kDifficultyCount]) {
    const Color titleColor = { 125, 50, 10, 255 };
    const Color labelColor = { 100, 55, 25, 255 };
    const Color infoColor = { 145, 55, 0, 255 };
    const Color hintColor = { 105, 65, 35, 255 };

    const char *title = "ROOMS";
    const int titleFont = 86;
    const int titleWidth = MeasureText(title, titleFont);
    DrawText(title, (screenWidth - titleWidth) / 2, 20, titleFont, titleColor);

    const int labelFont = 26;

    // --- Level size ---
    const char *sizeLabel = "SELECT LEVEL SIZE";
    DrawText(sizeLabel, (screenWidth - MeasureText(sizeLabel, labelFont)) / 2, 122, labelFont, labelColor);

    const int sizeCount = kMaxSize - kMinSize + 1;
    const float sizeButtonW = 130.0f;
    const float sizeButtonH = 56.0f;
    const float sizeGap = 16.0f;
    const float sizesTotalW = sizeCount * sizeButtonW + (sizeCount - 1) * sizeGap;
    const float sizesStartX = (screenWidth - sizesTotalW) / 2.0f;
    const float sizesY = 154.0f;

    for (int i = 0; i < sizeCount; i++) {
        const int size = kMinSize + i;
        Rectangle rect = { sizesStartX + i * (sizeButtonW + sizeGap), sizesY, sizeButtonW, sizeButtonH };
        char label[16];
        snprintf(label, sizeof(label), "%dx%d", size, size);
        if (DrawButton(rect, label, selectedSize == size, 30)) {
            selectedSize = size;
        }
    }

    // --- Difficulty ---
    const char *diffLabel = "SELECT DIFFICULTY";
    DrawText(diffLabel, (screenWidth - MeasureText(diffLabel, labelFont)) / 2, 226, labelFont, labelColor);

    const float diffButtonW = 280.0f;
    const float diffButtonH = 58.0f;
    const float diffGap = 30.0f;
    const float diffsTotalW = kDifficultyCount * diffButtonW + (kDifficultyCount - 1) * diffGap;
    const float diffsStartX = (screenWidth - diffsTotalW) / 2.0f;
    const float diffsY = 258.0f;

    for (int d = 0; d < kDifficultyCount; d++) {
        Rectangle rect = { diffsStartX + d * (diffButtonW + diffGap), diffsY, diffButtonW, diffButtonH };
        if (DrawButton(rect, kDifficultyLabels[d], selectedDifficulty == d, 32)) {
            selectedDifficulty = d;
        }
    }

    // --- Control scheme ---
    const char *controlLabel = "SELECT CONTROLS";
    DrawText(controlLabel, (screenWidth - MeasureText(controlLabel, labelFont)) / 2, 332, labelFont, labelColor);

    const float controlWidths[kControlCount] = { 300.0f, 600.0f };
    const float controlH = 58.0f;
    const float controlGap = 30.0f;
    const float controlsTotalW = controlWidths[0] + controlWidths[1] + controlGap;
    float controlX = (screenWidth - controlsTotalW) / 2.0f;
    const float controlsY = 364.0f;

    for (int i = 0; i < kControlCount; i++) {
        Rectangle rect = { controlX, controlsY, controlWidths[i], controlH };
        if (DrawButton(rect, kControlLabels[i], selectedControl == i, 26)) {
            selectedControl = i;
        }
        controlX += controlWidths[i] + controlGap;
    }

    // --- Game mode ---
    const char *modeLabel = "SELECT GAME MODE";
    DrawText(modeLabel, (screenWidth - MeasureText(modeLabel, labelFont)) / 2, 438, labelFont, labelColor);

    const float modeButtonW = 280.0f;
    const float modeButtonH = 60.0f;
    const float modeGap = 30.0f;
    const float modesTotalW = kModeCount * modeButtonW + (kModeCount - 1) * modeGap;
    const float modesStartX = (screenWidth - modesTotalW) / 2.0f;
    const float modesY = 470.0f;

    int action = 0;
    for (int m = 0; m < kModeCount; m++) {
        Rectangle rect = { modesStartX + m * (modeButtonW + modeGap), modesY, modeButtonW, modeButtonH };
        if (DrawButton(rect, kModeLabels[m], selectedMode == m, 30)) {
            selectedMode = m;
        }
    }

    // --- Second player / LOAD LEVEL / OPTIONS row below the game modes ---
    const float rowY = 542.0f;
    const float rowH = 52.0f;
    const float rowGap = 24.0f;
    const float p2W = 300.0f;
    const float loadW = 250.0f;
    const float optionsW = 230.0f;
    const float rowTotalW = p2W + loadW + optionsW + (2.0f * rowGap);
    const float rowStartX = (screenWidth - rowTotalW) / 2.0f;

    Rectangle p2Rect = { rowStartX, rowY, p2W, rowH };
    if (DrawButton(p2Rect, secondPlayerEnabled ? "2ND PLAYER: ON" : "2ND PLAYER: OFF",
                   secondPlayerEnabled, 27)) {
        secondPlayerEnabled = !secondPlayerEnabled;
    }

    Rectangle loadRect = { rowStartX + p2W + rowGap, rowY, loadW, rowH };
    if (DrawButton(loadRect, "LOAD LEVEL", false, 27)) {
        action = 2;
    }

    Rectangle optionsRect = { rowStartX + p2W + loadW + (2.0f * rowGap), rowY, optionsW, rowH };
    if (DrawButton(optionsRect, "OPTIONS", false, 27)) {
        action = 3;
    }

    // --- Twin start / bonuses / minotaur count / room colors row ---
    const float row2Y = 604.0f;
    const float row2H = 46.0f;
    const float twinW = 280.0f;
    const float bonusW = 270.0f;
    const float minoGroupW = 310.0f;
    const float colorGroupW = 280.0f;
    const float row2Gap = 20.0f;
    const bool showTwinStart = secondPlayerEnabled;
    const float row2TotalW = (showTwinStart ? twinW + row2Gap : 0.0f) +
                             bonusW + row2Gap + minoGroupW + row2Gap + colorGroupW;
    const float row2StartX = (screenWidth - row2TotalW) / 2.0f;

    float row2X = row2StartX;
    if (showTwinStart) {
        Rectangle twinRect = { row2X, row2Y, twinW, row2H };
        if (DrawButton(twinRect, twinStartEnabled ? "TWIN START: ON" : "TWIN START: OFF",
                       twinStartEnabled, 26)) {
            twinStartEnabled = !twinStartEnabled;
        }
        row2X += twinW + row2Gap;
    }

    const float bonusX = row2X;
    Rectangle bonusRect = { bonusX, row2Y, bonusW, row2H };
    if (DrawButton(bonusRect, bonusesEnabled ? "BONUSES : [ X ]" : "BONUSES : [   ]",
                   bonusesEnabled, 26)) {
        bonusesEnabled = !bonusesEnabled;
    }

    const float minoX = bonusX + bonusW + row2Gap;
    DrawText("MINOTAURS:", static_cast<int>(minoX), static_cast<int>(row2Y + 10.0f),
             24, labelColor);
    const float minusX = minoX + 150.0f;
    Rectangle minusRect = { minusX, row2Y, 44.0f, row2H };
    if (DrawButton(minusRect, "-", false, 28) && minotaurCount > 0) {
        minotaurCount--;
    }
    Rectangle countRect = { minusX + 52.0f, row2Y, 48.0f, row2H };
    DrawRectangleRec(countRect, Color{ 62, 42, 28, 250 });
    DrawRectangleLinesEx(countRect, 3, Color{ 145, 105, 75, 255 });
    char minoCountLabel[16];
    snprintf(minoCountLabel, sizeof(minoCountLabel), "%d", minotaurCount);
    DrawText(minoCountLabel,
             static_cast<int>(countRect.x + (countRect.width - MeasureText(minoCountLabel, 28)) / 2.0f),
             static_cast<int>(countRect.y + (countRect.height - 28) / 2.0f),
             28, WHITE);
    Rectangle plusRect = { minusX + 108.0f, row2Y, 44.0f, row2H };
    if (DrawButton(plusRect, "+", false, 28) && minotaurCount < kMaxMinotaurs) {
        minotaurCount++;
    }

    const float colorX = minoX + minoGroupW + row2Gap;
    DrawText("COLORS:", static_cast<int>(colorX), static_cast<int>(row2Y + 10.0f),
             24, labelColor);
    const float colorMinusX = colorX + 116.0f;
    Rectangle colorMinusRect = { colorMinusX, row2Y, 44.0f, row2H };
    if (DrawButton(colorMinusRect, "-", false, 28) && roomColorCount > 1) {
        roomColorCount--;
    }
    Rectangle colorCountRect = { colorMinusX + 52.0f, row2Y, 48.0f, row2H };
    DrawRectangleRec(colorCountRect, Color{ 62, 42, 28, 250 });
    DrawRectangleLinesEx(colorCountRect, 3, Color{ 145, 105, 75, 255 });
    char colorCountLabel[16];
    snprintf(colorCountLabel, sizeof(colorCountLabel), "%d", roomColorCount);
    DrawText(colorCountLabel,
             static_cast<int>(colorCountRect.x + (colorCountRect.width - MeasureText(colorCountLabel, 28)) / 2.0f),
             static_cast<int>(colorCountRect.y + (colorCountRect.height - 28) / 2.0f),
             28, WHITE);
    Rectangle colorPlusRect = { colorMinusX + 108.0f, row2Y, 44.0f, row2H };
    if (DrawButton(colorPlusRect, "+", false, 28) && roomColorCount < kMaxRoomColors) {
        roomColorCount++;
    }

    // --- Time attack duration ---
    if (selectedMode == 1) {
        const float durW = 170.0f;
        const float durH = 44.0f;
        const float durGap = 20.0f;
        const float dursTotalW = kTimeAttackCount * durW + (kTimeAttackCount - 1) * durGap;
        const float dursStartX = (screenWidth - dursTotalW) / 2.0f;
        const float dursY = 660.0f;
        for (int i = 0; i < kTimeAttackCount; i++) {
            Rectangle rect = { dursStartX + i * (durW + durGap), dursY, durW, durH };
            char label[16];
            snprintf(label, sizeof(label), "%d s", kTimeAttackOptions[i]);
            if (DrawButton(rect, label, selectedTimeAttack == i, 26)) {
                selectedTimeAttack = i;
            }
        }
    }

    // --- Mode / record info ---
    char info[192];
    if (selectedMode == 2) {
        const double best = bestTimes[selectedSize][selectedDifficulty];
        if (best >= 0.0) {
            snprintf(info, sizeof(info), "BEST TIME (%dx%d %s): %.2f s",
                     selectedSize, selectedSize, kDifficultyLabels[selectedDifficulty], best);
        } else {
            snprintf(info, sizeof(info), "BEST TIME (%dx%d %s): --",
                     selectedSize, selectedSize, kDifficultyLabels[selectedDifficulty]);
        }
        DrawText(info, (screenWidth - MeasureText(info, 27)) / 2, 664, 27, infoColor);
    } else if (selectedMode == 1) {
        snprintf(info, sizeof(info), "TIME ATTACK: reach the star before the timer reaches 0");
        DrawText(info, (screenWidth - MeasureText(info, 25)) / 2, 714, 25, infoColor);
    } else {
        snprintf(info, sizeof(info), "FREE: no timer - Q/W resize and right click generates a new layout");
        DrawText(info, (screenWidth - MeasureText(info, 25)) / 2, 664, 25, infoColor);
    }

    // --- START / PLAY ONLINE ---
    const float startW = 360.0f;
    const float onlineW = 360.0f;
    const float startGap = 30.0f;
    const float startX = (screenWidth - (startW + onlineW + startGap)) / 2.0f;
    Rectangle startRect = { startX, 756.0f, startW, 78.0f };
    Rectangle onlineRect = { startX + startW + startGap, 756.0f, onlineW, 78.0f };
    {
        const Vector2 mouse = vdisplay::MousePosition();
        const bool hover = CheckCollisionPointRec(mouse, startRect);
        DrawRectangleRec(startRect, hover ? Color{ 45, 150, 80, 255 } : Color{ 30, 110, 60, 255 });
        DrawRectangleLinesEx(startRect, 4, hover ? GREEN : LIME);
        const char *startText = "START";
        const int startFont = 46;
        const int tw = MeasureText(startText, startFont);
        DrawText(startText,
                 static_cast<int>(startRect.x + (startRect.width - tw) / 2.0f),
                 static_cast<int>(startRect.y + (startRect.height - startFont) / 2.0f),
                 startFont, WHITE);
        if (hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            action = 1;
        }

        const bool onlineHover = CheckCollisionPointRec(mouse, onlineRect);
        DrawRectangleRec(onlineRect, onlineHover ? Color{ 55, 105, 150, 255 } : Color{ 35, 72, 108, 255 });
        DrawRectangleLinesEx(onlineRect, 4, onlineHover ? SKYBLUE : BLUE);
        const char *onlineText = "PLAY ONLINE";
        const int onlineFont = 38;
        const int ow = MeasureText(onlineText, onlineFont);
        DrawText(onlineText,
                 static_cast<int>(onlineRect.x + (onlineRect.width - ow) / 2.0f),
                 static_cast<int>(onlineRect.y + (onlineRect.height - onlineFont) / 2.0f),
                 onlineFont, WHITE);
        if (onlineHover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
            action = 5;
        }
    }

    if (!loadedName.empty()) {
        const std::string loadedText = "LOADED: " + loadedName;
        const int loadedFont = 26;
        const int loadedW = MeasureText(loadedText.c_str(), loadedFont);
        const int loadedX = (screenWidth - loadedW) / 2;
        DrawText(loadedText.c_str(), loadedX, 842, loadedFont, Color{ 30, 105, 55, 255 });
        Rectangle clearRect = { static_cast<float>(loadedX + loadedW + 18), 838.0f, 116.0f, 36.0f };
        if (DrawButton(clearRect, "CLEAR", false, 21)) {
            action = 4;
        }
    }

    const char *hint1 = "Mouse: cursor moves P1, LMB rotates P1   |   Keyboard: each player hops with own keys and has own rotate key";
    const char *hint2 = "SPRINT = best time record   |   TIME ATTACK = fixed time limit   |   FREE = Q/W resize + RMB new layout";
    const char *hint3 = "In game press S to save the current level as level_<date>.rooms next to the game";
    const char *hint4 = "TWIN START ON = both players spawn in one room, OFF = random rooms   |   MINOTAURS = avoid the devil, touching it kills you";
    const char *hint5 = "ESC exits the game from this menu";
    DrawText(hint1, (screenWidth - MeasureText(hint1, 21)) / 2, 894, 21, hintColor);
    DrawText(hint2, (screenWidth - MeasureText(hint2, 21)) / 2, 928, 21, hintColor);
    DrawText(hint3, (screenWidth - MeasureText(hint3, 21)) / 2, 962, 21, hintColor);
    DrawText(hint4, (screenWidth - MeasureText(hint4, 21)) / 2, 996, 21, hintColor);
    DrawText(hint5, (screenWidth - MeasureText(hint5, 21)) / 2, 1030, 21, hintColor);

    return action;
}

bool DrawOptions(int screenWidth, int screenHeight,
                 KeyBindings &p1Keys, KeyBindings &p2Keys,
                 int &p1ColorIndex, int &p2ColorIndex,
                 int &waitingPlayer, int &waitingSlot,
                 bool &fullscreen, int &resolutionIndex,
                 bool &displayChanged) {
    const Color titleColor = { 125, 50, 10, 255 };
    const Color labelColor = { 100, 55, 25, 255 };
    const Color hintColor = { 105, 65, 35, 255 };

    const char *title = "OPTIONS";
    const int titleFont = 68;
    DrawText(title, (screenWidth - MeasureText(title, titleFont)) / 2, 15, titleFont, titleColor);

    const char *subtitle = "Pick a player color and click a key button, then press the new key. ESC cancels binding or goes back.";
    DrawText(subtitle, (screenWidth - MeasureText(subtitle, 24)) / 2, 95, 24, labelColor);

    const float panelW = 700.0f;
    const float panelH = 580.0f;
    const float panelGap = 60.0f;
    const float panelY = 130.0f;
    const float panel1X = (screenWidth - (2.0f * panelW + panelGap)) / 2.0f;
    const float panel2X = panel1X + panelW + panelGap;

    const char *dirLabels[5] = { "UP", "DOWN", "LEFT", "RIGHT", "ROTATE" };
    int *p1Slots[5] = { &p1Keys.up, &p1Keys.down, &p1Keys.left, &p1Keys.right, &p1Keys.rotate };
    int *p2Slots[5] = { &p2Keys.up, &p2Keys.down, &p2Keys.left, &p2Keys.right, &p2Keys.rotate };

    auto drawKeyButton = [&](Rectangle keyRect, const char *label, bool waiting, bool clickable) {
        const Vector2 mouse = vdisplay::MousePosition();
        const bool hover = clickable && CheckCollisionPointRec(mouse, keyRect);
        Color fill = waiting ? Color{ 190, 85, 20, 255 }
                             : (hover ? Color{ 95, 64, 42, 255 } : Color{ 42, 30, 22, 250 });
        Color border = waiting ? Color{ 255, 210, 130, 255 }
                               : (hover ? Color{ 235, 200, 160, 255 } : Color{ 145, 105, 75, 255 });
        DrawRectangleRec(keyRect, fill);
        DrawRectangleLinesEx(keyRect, 3, border);
        const int font = waiting ? 24 : 28;
        DrawText(label,
                 static_cast<int>(keyRect.x + (keyRect.width - MeasureText(label, font)) / 2.0f),
                 static_cast<int>(keyRect.y + (keyRect.height - font) / 2.0f),
                 font, WHITE);
        return hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT);
    };

    auto drawPanel = [&](float panelX, const char *header, Color accent,
                         int playerIndex, int *slots[5], int &colorIndex) {
        DrawRectangleRec({ panelX, panelY, panelW, panelH }, Color{ 62, 42, 28, 210 });
        DrawRectangleLinesEx({ panelX, panelY, panelW, panelH }, 4, accent);
        DrawText(header,
                 static_cast<int>(panelX + (panelW - MeasureText(header, 36)) / 2.0f),
                 static_cast<int>(panelY + 16.0f),
                 36, accent);

        for (int i = 0; i < 5; i++) {
            const float rowY = panelY + 68.0f + i * 74.0f;
            DrawText(dirLabels[i], static_cast<int>(panelX + 55.0f),
                     static_cast<int>(rowY + 14.0f), 28, WHITE);

            Rectangle keyRect = { panelX + 300.0f, rowY, 340.0f, 58.0f };
            const bool isWaiting = (waitingPlayer == playerIndex && waitingSlot == i);
            const char *keyLabel = isWaiting ? "PRESS A KEY..." : KeyDisplayName(*slots[i]);
            if (drawKeyButton(keyRect, keyLabel, isWaiting, waitingPlayer == 0)) {
                waitingPlayer = playerIndex;
                waitingSlot = i;
                // Drop any stale queued keys before capturing the new binding.
                while (GetKeyPressed() != 0) {}
            }
        }

        // Color palette shared with rooms: choose one of the 7 room colors.
        DrawText("COLOR", static_cast<int>(panelX + 55.0f),
                 static_cast<int>(panelY + 448.0f), 28, WHITE);
        const float swatchW = 72.0f;
        const float swatchH = 56.0f;
        const float swatchGap = 14.0f;
        const float swatchesTotalW = 7.0f * swatchW + 6.0f * swatchGap;
        const float swatchesX = panelX + (panelW - swatchesTotalW) / 2.0f;
        const float swatchesY = panelY + 488.0f;
        const Vector2 mouse = vdisplay::MousePosition();
        for (int c = 0; c < 7; c++) {
            Rectangle swatch = { swatchesX + c * (swatchW + swatchGap), swatchesY, swatchW, swatchH };
            const bool selected = (colorIndex == c);
            const bool hover = CheckCollisionPointRec(mouse, swatch);
            DrawRectangleRec(swatch, kRoomColorPalette[c]);
            DrawRectangleLinesEx(swatch, selected ? 5 : 2,
                                 selected ? Color{ 255, 230, 130, 255 }
                                          : (hover ? Color{ 240, 220, 190, 255 }
                                                   : Color{ 35, 25, 18, 255 }));
            if (waitingPlayer == 0 && hover && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                colorIndex = c;
            }
        }
    };

    drawPanel(panel1X, "PLAYER 1", kRoomColorPalette[p1ColorIndex], 1, p1Slots, p1ColorIndex);
    drawPanel(panel2X, "PLAYER 2", kRoomColorPalette[p2ColorIndex], 2, p2Slots, p2ColorIndex);

    const char *note = "Colors are the same 7 colors used by rooms. Each player has their own rotate key (P1 mouse: LMB also rotates).";
    DrawText(note, (screenWidth - MeasureText(note, 22)) / 2, 720, 22, hintColor);

    // --- Display settings panel ---
    const float dispW = 1500.0f;
    const float dispH = 196.0f;
    const float dispX = (screenWidth - dispW) / 2.0f;
    const float dispY = 755.0f;
    const Rectangle dispRect = { dispX, dispY, dispW, dispH };
    DrawRectangleRec(dispRect, Color{ 62, 42, 28, 210 });
    DrawRectangleLinesEx(dispRect, 4, Color{ 145, 105, 75, 255 });
    DrawText("DISPLAY", static_cast<int>(dispX + 26.0f),
             static_cast<int>(dispY + 14.0f), 30, Color{ 255, 210, 130, 255 });

    Rectangle fsRect = { dispX + 30.0f, dispY + 68.0f, 310.0f, 62.0f };
    if (waitingPlayer == 0 &&
        DrawButton(fsRect, fullscreen ? "FULLSCREEN: ON" : "FULLSCREEN: OFF",
                   fullscreen, 26)) {
        fullscreen = !fullscreen;
        displayChanged = true;
    } else if (waitingPlayer != 0) {
        DrawButton(fsRect, fullscreen ? "FULLSCREEN: ON" : "FULLSCREEN: OFF",
                   fullscreen, 26);
    }

    DrawText("RESOLUTION", static_cast<int>(dispX + 370.0f),
             static_cast<int>(dispY + 14.0f), 26, WHITE);
    const float resBtnW = 258.0f;
    const float resBtnH = 46.0f;
    const float resGapX = 16.0f;
    const float resGapY = 12.0f;
    const float resStartX = dispX + 370.0f;
    const float resStartY = dispY + 50.0f;
    for (int i = 0; i < kResolutionCount; i++) {
        const int col = i % 4;
        const int row = i / 4;
        Rectangle resRect = {
            resStartX + col * (resBtnW + resGapX),
            resStartY + row * (resBtnH + resGapY),
            resBtnW, resBtnH
        };
        const bool selected = (resolutionIndex == i);
        const bool clicked = DrawButton(resRect, kResolutions[i].label, selected, 24);
        if (clicked && waitingPlayer == 0) {
            resolutionIndex = i;
            displayChanged = true;
        }
    }
#ifdef __EMSCRIPTEN__
    const char *displayNote = "In the browser the game scales to the page; resolution sets the render quality.";
#else
    const char *displayNote = "Resolution changes window size in windowed mode and render resolution in fullscreen.";
#endif
    DrawText(displayNote,
             static_cast<int>(dispX + 30.0f),
             static_cast<int>(dispY + 162.0f), 19, hintColor);

    Rectangle backRect = { (screenWidth - 300.0f) / 2.0f, 970.0f, 300.0f, 58.0f };
    const Vector2 mouse = vdisplay::MousePosition();
    const bool hoverBack = CheckCollisionPointRec(mouse, backRect);
    DrawRectangleRec(backRect, hoverBack ? Color{ 95, 64, 42, 255 } : Color{ 62, 42, 28, 250 });
    DrawRectangleLinesEx(backRect, 3, hoverBack ? Color{ 235, 200, 160, 255 } : Color{ 145, 105, 75, 255 });
    DrawText("BACK",
             static_cast<int>(backRect.x + (backRect.width - MeasureText("BACK", 34)) / 2.0f),
             static_cast<int>(backRect.y + (backRect.height - 34) / 2.0f),
             34, WHITE);

    bool back = false;
    if (waitingPlayer == 0 && hoverBack && IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
        back = true;
    }
    if (waitingPlayer == 0 && IsKeyPressed(KEY_ESCAPE)) {
        back = true;
    }
    return back;
}

// Returns: -2 = nothing, -1 = BACK, >= 0 = index of selected level.
int DrawLoadLevel(int screenWidth, int screenHeight,
                  const std::vector<std::filesystem::path> &levels,
                  int &scroll, const std::string &error) {
    const Color titleColor = { 125, 50, 10, 255 };
    const Color labelColor = { 100, 55, 25, 255 };
    const Color hintColor = { 105, 65, 35, 255 };

    const char *title = "LOAD LEVEL";
    const int titleFont = 80;
    DrawText(title, (screenWidth - MeasureText(title, titleFont)) / 2, 35, titleFont, titleColor);

    const char *subtitle = "Saved levels next to the game (*.rooms only)";
    DrawText(subtitle, (screenWidth - MeasureText(subtitle, 26)) / 2, 130, 26, labelColor);

    const int visibleRows = 9;
    const float rowW = 1000.0f;
    const float rowH = 58.0f;
    const float rowGap = 10.0f;
    const float listY = 185.0f;
    const float rowX = (screenWidth - rowW) / 2.0f;

    int result = -2;
    if (levels.empty()) {
        const char *emptyText = "No saved levels found.";
        DrawText(emptyText, (screenWidth - MeasureText(emptyText, 40)) / 2, 430, 40, labelColor);
    } else {
        const int maxScroll = std::max(0, static_cast<int>(levels.size()) - visibleRows);
        const float wheel = GetMouseWheelMove();
        if (wheel != 0.0f) {
            scroll -= static_cast<int>(wheel);
        }
        scroll = std::clamp(scroll, 0, maxScroll);

        for (int i = 0; i < visibleRows; i++) {
            const int idx = scroll + i;
            if (idx >= static_cast<int>(levels.size())) break;
            Rectangle rect = { rowX, listY + i * (rowH + rowGap), rowW, rowH };
            const std::string label = levels[idx].filename().string();
            if (DrawButton(rect, label.c_str(), false, 26)) {
                result = idx;
            }
        }

        if (static_cast<int>(levels.size()) > visibleRows) {
            char scrollText[96];
            const int first = scroll + 1;
            const int last = std::min(scroll + visibleRows, static_cast<int>(levels.size()));
            snprintf(scrollText, sizeof(scrollText), "Showing %d-%d of %d - use mouse wheel to scroll",
                     first, last, static_cast<int>(levels.size()));
            DrawText(scrollText, (screenWidth - MeasureText(scrollText, 24)) / 2, 856, 24, hintColor);
        }
    }

    if (!error.empty()) {
        DrawText(error.c_str(), (screenWidth - MeasureText(error.c_str(), 28)) / 2, 860, 28, MAROON);
    }

    Rectangle backRect = { (screenWidth - 300.0f) / 2.0f, 920.0f, 300.0f, 62.0f };
    if (DrawButton(backRect, "BACK", false, 32)) {
        result = -1;
    }
    return result;
}

// Returns: 0 = nothing, 1 = HOST GAME, 2 = JOIN GAME, 3 = BACK.
int DrawOnline(int screenWidth, int screenHeight,
               const std::string &address,
               const std::vector<std::string> &localIps,
               const std::string &status,
               bool hosting, bool joining,
               const std::string &error) {
    const Color titleColor = { 125, 50, 10, 255 };
    const Color labelColor = { 100, 55, 25, 255 };
    const Color hintColor = { 105, 65, 35, 255 };

    const char *title = "PLAY ONLINE";
    const int titleFont = 80;
    DrawText(title, (screenWidth - MeasureText(title, titleFont)) / 2, 35, titleFont, titleColor);

#ifdef __EMSCRIPTEN__
    const char *unavailable = "Online multiplayer is available in the desktop version only.";
    DrawText(unavailable, (screenWidth - MeasureText(unavailable, 34)) / 2, 360, 34, MAROON);
    const char *reason = "Browsers cannot open the raw TCP/IP sockets used by the host/join mode.";
    DrawText(reason, (screenWidth - MeasureText(reason, 26)) / 2, 430, 26, labelColor);
    Rectangle backRect = { (screenWidth - 300.0f) / 2.0f, 880.0f, 300.0f, 64.0f };
    if (DrawButton(backRect, "BACK", false, 34) || IsKeyPressed(KEY_ESCAPE)) {
        return 3;
    }
    return 0;
#else
    const char *subtitle = "TCP/IP online: one player hosts, the other joins with the host's IP address.";
    DrawText(subtitle, (screenWidth - MeasureText(subtitle, 26)) / 2, 130, 26, labelColor);

    const char *addrLabel = "HOST IP ADDRESS";
    DrawText(addrLabel, (screenWidth - MeasureText(addrLabel, 30)) / 2, 220, 30, labelColor);

    Rectangle addrRect = { (screenWidth - 800.0f) / 2.0f, 265.0f, 800.0f, 74.0f };
    const bool busy = hosting || joining;
    DrawRectangleRec(addrRect, busy ? Color{ 52, 46, 42, 235 } : Color{ 40, 30, 24, 250 });
    DrawRectangleLinesEx(addrRect, 3, busy ? Color{ 110, 100, 90, 255 } : Color{ 190, 145, 100, 255 });
    const int addrFont = 40;
    const int addrW = MeasureText(address.c_str(), addrFont);
    const int addrX = static_cast<int>(addrRect.x + (addrRect.width - addrW) / 2.0f);
    const int addrY = static_cast<int>(addrRect.y + (addrRect.height - addrFont) / 2.0f);
    DrawText(address.c_str(), addrX, addrY, addrFont, busy ? GRAY : WHITE);
    if (!busy && fmodf(GetTime(), 1.0f) < 0.5f) {
        DrawRectangle(addrX + addrW + 4, addrY + 4, 4, addrFont - 6, WHITE);
    }

    const char *tip = "Same computer: keep 127.0.0.1. LAN: start a host first, then type its local IP here (Backspace edits).";
    DrawText(tip, (screenWidth - MeasureText(tip, 23)) / 2, 362, 23, hintColor);

    const float btnW = 360.0f;
    const float btnH = 78.0f;
    const float btnGap = 40.0f;
    const float btnX = (screenWidth - (2.0f * btnW + btnGap)) / 2.0f;
    const float btnY = 450.0f;
    int action = 0;

    Rectangle hostRect = { btnX, btnY, btnW, btnH };
    Rectangle joinRect = { btnX + btnW + btnGap, btnY, btnW, btnH };
    if (DrawButton(hostRect, hosting ? "HOSTING..." : "HOST GAME", hosting, 34)) {
        action = 1;
    }
    if (DrawButton(joinRect, joining ? "JOINING..." : "JOIN GAME", joining, 34)) {
        action = 2;
    }

    const char *explain = "Host controls PLAYER 1. The guest controls PLAYER 2 with the P2 keys from OPTIONS.";
    DrawText(explain, (screenWidth - MeasureText(explain, 24)) / 2, 566, 24, labelColor);

    if (!status.empty()) {
        DrawText(status.c_str(),
                 (screenWidth - MeasureText(status.c_str(), 30)) / 2,
                 628, 30, Color{ 30, 105, 55, 255 });
    }

    if (hosting && !localIps.empty()) {
        std::string ipLine = "YOUR LOCAL IP:";
        for (size_t i = 0; i < localIps.size(); i++) {
            if (i > 0) ipLine += "  |  ";
            ipLine += localIps[i];
        }
        ipLine += "   PORT: 7777";
        const int ipFont = 26;
        if (MeasureText(ipLine.c_str(), ipFont) > screenWidth - 160) {
            ipLine = "LOCAL IP: " + localIps[0] + "   PORT: 7777";
        }
        DrawText(ipLine.c_str(),
                 (screenWidth - MeasureText(ipLine.c_str(), ipFont)) / 2,
                 676, ipFont, labelColor);
    }

    if (!error.empty()) {
        DrawText(error.c_str(),
                 (screenWidth - MeasureText(error.c_str(), 28)) / 2,
                 730, 28, MAROON);
    }

    const char *controlsHint = "P2 defaults: W/A/S/D move, E rotates. Guest input is sent to the host, who runs the game.";
    DrawText(controlsHint, (screenWidth - MeasureText(controlsHint, 22)) / 2, 790, 22, hintColor);

    Rectangle backRect = { (screenWidth - 300.0f) / 2.0f, 880.0f, 300.0f, 64.0f };
    if (DrawButton(backRect, "BACK", false, 34)) {
        action = 3;
    }
    if (IsKeyPressed(KEY_ESCAPE)) {
        action = 3;
    }
    return action;
#endif
}

} // namespace

//------------------------------------------------------------------------------------
// Program main entry point
//------------------------------------------------------------------------------------
int main(void) {
    // Initialization
    //--------------------------------------------------------------------------------------
    constexpr int screen_width = 1920;
    constexpr int screen_height = 1080;

    SetConfigFlags(FLAG_VSYNC_HINT);
    InitWindow(screen_width, screen_height, "Rooms - prototype");
    SetTargetFPS(60);
    SetExitKey(KEY_NULL); // ESC is handled by the game screens.

    srand(static_cast<unsigned>(time(NULL)));

    webplatform::MountPersistence();
    webplatform::WaitForPersistence();

    double bestTimes[kMaxSize + 1][kDifficultyCount];
    LoadBestTimes(bestTimes);

    const Color menuBackground = { 255, 224, 178, 255 }; // pale orange
    const int riverBlurScale = 5;
    RenderTexture2D riverTexture = LoadRenderTexture(screen_width / riverBlurScale,
                                                     screen_height / riverBlurScale);
    SetTextureFilter(riverTexture.texture, TEXTURE_FILTER_BILINEAR);
    RoomRiver river;
    river.Init(riverTexture.texture.width, riverTexture.texture.height,
               1.0f / static_cast<float>(riverBlurScale));

    RenderTexture2D virtualTarget = LoadRenderTexture(screen_width, screen_height);
    SetTextureFilter(virtualTarget.texture, TEXTURE_FILTER_BILINEAR);

    Player player;
    Player player2;
    std::unique_ptr<Game> game;

    enum class Screen { Menu, LoadLevel, Options, Online, Playing };
    Screen screen = Screen::Menu;

    int selectedSize = 5;
    int selectedDifficulty = 0;
    int selectedControl = 0;
    int selectedMode = 2; // Sprint (best time record) by default
    int selectedTimeAttack = 0; // 60 s
    bool secondPlayerEnabled = false;
    bool twinStartEnabled = true;
    bool bonusesEnabled = true;
    int minotaurCount = 0;
    int roomColorCount = kMaxRoomColors;
    KeyBindings p1Keys = DefaultPlayer1Keys();
    KeyBindings p2Keys = DefaultPlayer2Keys();
    int p1ColorIndex = 6; // WHITE (same palette as rooms)
    int p2ColorIndex = 5; // PURPLE
    player.SetColor(kRoomColorPalette[p1ColorIndex]);
    player2.SetColor(kRoomColorPalette[p2ColorIndex]);
    int waitingPlayer = 0; // 0 = not rebinding, 1 = player 1, 2 = player 2
    int waitingSlot = 0;   // 0 = up, 1 = down, 2 = left, 3 = right, 4 = rotate
    bool fullscreen = false;
    int resolutionIndex = kDefaultResolutionIndex;
    bool pendingDisplayApply = false;
    double pendingWindowResizeAt = 0.0;

    auto applyResolution = [&](int index) {
        const ResolutionOption &res = kResolutions[index];
        if (virtualTarget.texture.width != res.width ||
            virtualTarget.texture.height != res.height) {
            UnloadRenderTexture(virtualTarget);
            virtualTarget = LoadRenderTexture(res.width, res.height);
            SetTextureFilter(virtualTarget.texture, TEXTURE_FILTER_BILINEAR);
        }
        vdisplay::SetTargetSize(res.width, res.height);
    };

    std::vector<std::filesystem::path> savedLevels;
    std::optional<levelgen::LevelSpec> pendingLevel;
    int pendingDifficulty = 0;
    std::string loadedLevelName;
    int loadScroll = 0;
    std::string loadError;
    std::string saveToast;
    double saveToastUntil = 0.0;

    NetPeer onlinePeer;
    bool onlineHost = false;
    bool onlineClient = false;
    uint32_t onlineRoundId = 1;
    OnlineSnapshot lastOnlineSnapshot;
    std::string onlineAddress = "127.0.0.1";
    std::string onlineError;

    double startTime = 0.0;
    double elapsedTime = 0.0;
    double timeAttackDuration = 0.0;
    double timeAttackRemaining = 0.0;
    bool timeUp = false;
    bool wonHandled = false;

    auto resetRunState = [&](GameMode mode) {
        game->ConsumeTimerReset();
        startTime = GetTime();
        elapsedTime = 0.0;
        timeAttackDuration = (mode == GameMode::TimeAttack)
            ? static_cast<double>(kTimeAttackOptions[selectedTimeAttack])
            : 0.0;
        timeAttackRemaining = timeAttackDuration;
        timeUp = false;
        wonHandled = false;
        saveToast.clear();
        saveToastUntil = 0.0;
    };

    while (!WindowShouldClose()) // Detect window close button or ESC key
    {
        if (onlineHost || onlineClient)
        {
            onlinePeer.Poll();
        }
        if (pendingDisplayApply)
        {
            pendingDisplayApply = false;
            const bool isFs = IsWindowFullscreen();
#ifdef __EMSCRIPTEN__
            if (fullscreen && !isFs)
            {
                ToggleFullscreen();
            }
            else if (!fullscreen && isFs)
            {
                ToggleFullscreen();
            }
            // The browser controls the canvas size; resolution only changes
            // the internal render target.
#else
            if (fullscreen && !isFs)
            {
                pendingWindowResizeAt = 0.0;
                ToggleFullscreen();
            }
            else if (!fullscreen && isFs)
            {
                ToggleFullscreen();
                // macOS animated fullscreen exit: resize once the window is
                // back in windowed state.
                pendingWindowResizeAt = GetTime() + 0.6;
            }
            else if (!fullscreen)
            {
                const ResolutionOption &res = kResolutions[resolutionIndex];
                if (GetScreenWidth() != res.width || GetScreenHeight() != res.height)
                {
                    SetWindowSize(res.width, res.height);
                }
            }
#endif
            applyResolution(resolutionIndex);
        }
#ifndef __EMSCRIPTEN__
        if (pendingWindowResizeAt > 0.0 && GetTime() >= pendingWindowResizeAt)
        {
            pendingWindowResizeAt = 0.0;
            const ResolutionOption &res = kResolutions[resolutionIndex];
            SetWindowSize(res.width, res.height);
        }
#endif
        if (screen == Screen::Menu && IsKeyPressed(KEY_ESCAPE))
        {
            break;
        }

        player.SetColor(kRoomColorPalette[p1ColorIndex]);
        player2.SetColor(kRoomColorPalette[p2ColorIndex]);
        BeginDrawing();

        if (screen != Screen::Playing)
        {
            river.Update(GetFrameTime());
            BeginTextureMode(riverTexture);
            ClearBackground(menuBackground);
            river.Draw();
            EndTextureMode();
        }

        vdisplay::BeginVirtualView(virtualTarget,
                                   (screen != Screen::Playing) ? menuBackground : Color{ 0, 0, 0, 255 });

        if (screen != Screen::Playing)
        {
            DrawTexturePro(riverTexture.texture,
                           Rectangle{ 0.0f, 0.0f,
                                      static_cast<float>(riverTexture.texture.width),
                                      -static_cast<float>(riverTexture.texture.height) },
                           Rectangle{ 0.0f, 0.0f,
                                      static_cast<float>(screen_width),
                                      static_cast<float>(screen_height) },
                           Vector2{ 0.0f, 0.0f }, 0.0f, WHITE);
            // Heavy pale-orange wash so the grid stays subtle behind the menu.
            DrawRectangle(0, 0, screen_width, screen_height, Color{ 255, 224, 178, 150 });

            gamecursor::SetVisible(true);

            if (screen == Screen::Menu)
            {
                const int action = DrawMenu(screen_width, screen_height,
                                            selectedSize, selectedDifficulty,
                                            selectedControl, selectedMode,
                                            selectedTimeAttack, loadedLevelName,
                                            secondPlayerEnabled, twinStartEnabled,
                                            bonusesEnabled, minotaurCount, roomColorCount,
                                            bestTimes);
                if (action == 1)
                {
                    const auto control = (selectedControl == 0) ? ControlScheme::Mouse : ControlScheme::Keyboard;
                    const auto mode = static_cast<GameMode>(selectedMode);
                    Player *second = secondPlayerEnabled ? &player2 : nullptr;

                    if (pendingLevel.has_value())
                    {
                        const auto loadedDifficulty = static_cast<levelgen::Difficulty>(
                            std::clamp(pendingDifficulty, 0, 2));
                        game = std::make_unique<Game>(*pendingLevel, screen_width, screen_height, &player,
                                                      loadedDifficulty, control, mode,
                                                      p1Keys, p2Keys, second,
                                                      twinStartEnabled, minotaurCount,
                                                      bonusesEnabled, roomColorCount);
                        pendingLevel.reset();
                        loadedLevelName.clear();
                    }
                    else
                    {
                        const auto difficulty = static_cast<levelgen::Difficulty>(selectedDifficulty);
                        game = std::make_unique<Game>(selectedSize, screen_width, screen_height, &player,
                                                      difficulty, control, mode,
                                                      p1Keys, p2Keys, second,
                                                      twinStartEnabled, minotaurCount,
                                                      bonusesEnabled, roomColorCount);
                    }
                    resetRunState(mode);
                    screen = Screen::Playing;
                }
                else if (action == 2)
                {
                    savedLevels = levelio::ListSavedLevels(levelio::GameDirectory());
                    loadScroll = 0;
                    loadError.clear();
                    screen = Screen::LoadLevel;
                }
                else if (action == 3)
                {
                    waitingPlayer = 0;
                    waitingSlot = 0;
                    screen = Screen::Options;
                }
                else if (action == 4)
                {
                    pendingLevel.reset();
                    loadedLevelName.clear();
                }
                else if (action == 5)
                {
                    onlinePeer.Close();
                    onlineHost = false;
                    onlineClient = false;
                    onlineError.clear();
                    screen = Screen::Online;
                }
            }
            else if (screen == Screen::LoadLevel)
            {
                const int chosen = DrawLoadLevel(screen_width, screen_height,
                                                 savedLevels, loadScroll, loadError);
                if (chosen == -1 || IsKeyPressed(KEY_ESCAPE))
                {
                    screen = Screen::Menu;
                    loadError.clear();
                }
                else if (chosen >= 0 && chosen < static_cast<int>(savedLevels.size()))
                {
                    levelgen::LevelSpec spec;
                    int savedDifficulty = 0;
                    if (levelio::LoadLevel(savedLevels[chosen], spec, savedDifficulty))
                    {
                        // Return to the menu with the loaded level pending; the
                        // player then chooses mode/time/controls before START.
                        pendingLevel = spec;
                        pendingDifficulty = std::clamp(savedDifficulty, 0, 2);
                        loadedLevelName = savedLevels[chosen].filename().string();
                        selectedSize = spec.size;
                        selectedDifficulty = pendingDifficulty;
                        loadError.clear();
                        screen = Screen::Menu;
                    }
                    else
                    {
                        loadError = "Could not load selected level (invalid .rooms file).";
                    }
                }
            }
            else if (screen == Screen::Options)
            {
                bool escapeConsumed = false;
                if (waitingPlayer != 0)
                {
                    int key = GetKeyPressed();
                    while (key != 0)
                    {
                        if (key == KEY_ESCAPE)
                        {
                            waitingPlayer = 0;
                            escapeConsumed = true;
                            break;
                        }
                        KeyBindings &keys = (waitingPlayer == 1) ? p1Keys : p2Keys;
                        switch (waitingSlot)
                        {
                            case 0: keys.up = key; break;
                            case 1: keys.down = key; break;
                            case 2: keys.left = key; break;
                            case 3: keys.right = key; break;
                            case 4: keys.rotate = key; break;
                            default: break;
                        }
                        waitingPlayer = 0;
                        break;
                    }
                }
                bool displayChanged = false;
                const bool back = DrawOptions(screen_width, screen_height, p1Keys, p2Keys,
                                              p1ColorIndex, p2ColorIndex,
                                              waitingPlayer, waitingSlot,
                                              fullscreen, resolutionIndex, displayChanged);
                if (displayChanged)
                {
                    // Apply outside the render-texture pass, before the next frame.
                    pendingDisplayApply = true;
                }
                if (back && !escapeConsumed)
                {
                    waitingPlayer = 0;
                    waitingSlot = 0;
                    screen = Screen::Menu;
                }
            }
            else // Online
            {
                if (onlineHost)
                {
                    if (onlinePeer.HasError())
                    {
                        onlineError = onlinePeer.GetError();
                        onlinePeer.Close();
                        onlineHost = false;
                        onlineClient = false;
                    }
                    else if (onlinePeer.IsConnected())
                    {
                        const auto control = (selectedControl == 0) ? ControlScheme::Mouse : ControlScheme::Keyboard;
                        const auto mode = static_cast<GameMode>(selectedMode);
                        if (pendingLevel.has_value())
                        {
                            const auto loadedDifficulty = static_cast<levelgen::Difficulty>(
                                std::clamp(pendingDifficulty, 0, 2));
                            game = std::make_unique<Game>(*pendingLevel, screen_width, screen_height, &player,
                                                          loadedDifficulty, control, mode,
                                                          p1Keys, p2Keys, &player2,
                                                          twinStartEnabled, minotaurCount,
                                                          bonusesEnabled, roomColorCount);
                            pendingLevel.reset();
                            loadedLevelName.clear();
                        }
                        else
                        {
                            const auto difficulty = static_cast<levelgen::Difficulty>(selectedDifficulty);
                            game = std::make_unique<Game>(selectedSize, screen_width, screen_height, &player,
                                                          difficulty, control, mode,
                                                          p1Keys, p2Keys, &player2,
                                                          twinStartEnabled, minotaurCount,
                                                          bonusesEnabled, roomColorCount);
                        }
                        game->SetRemotePlayer2(true);
                        onlineRoundId++;
                        resetRunState(mode);
                        onlineError.clear();
                        screen = Screen::Playing;
                    }
                }
                else if (onlineClient)
                {
                    if (onlinePeer.HasError())
                    {
                        onlineError = onlinePeer.GetError();
                        onlinePeer.Close();
                        onlineClient = false;
                    }
                    else if (onlinePeer.IsConnected())
                    {
                        uint8_t msgType = 0;
                        std::vector<uint8_t> payload;
                        bool gotFirstSnapshot = false;
                        while (onlinePeer.PopMessage(msgType, payload))
                        {
                            if (msgType == static_cast<uint8_t>(NetMessageType::Snapshot))
                            {
                                OnlineSnapshot snap;
                                if (netproto::DeserializeSnapshot(payload.data(), payload.size(), snap))
                                {
                                    lastOnlineSnapshot = snap;
                                    gotFirstSnapshot = true;
                                }
                            }
                        }
                        if (gotFirstSnapshot)
                        {
                            p1ColorIndex = std::clamp(static_cast<int>(lastOnlineSnapshot.p1ColorIndex), 0, 6);
                            p2ColorIndex = std::clamp(static_cast<int>(lastOnlineSnapshot.p2ColorIndex), 0, 6);
                            player.SetColor(kRoomColorPalette[p1ColorIndex]);
                            player2.SetColor(kRoomColorPalette[p2ColorIndex]);
                            game = std::make_unique<Game>(lastOnlineSnapshot, screen_width, screen_height,
                                                          &player, &player2, p2Keys);
                            resetRunState(game->GetMode());
                            onlineError.clear();
                            screen = Screen::Playing;
                        }
                    }
                }

                if (screen == Screen::Online)
                {
                    if (!onlineHost && !onlineClient)
                    {
                        int ch = GetCharPressed();
                        while (ch != 0)
                        {
                            const bool allowed =
                                (ch >= '0' && ch <= '9') ||
                                (ch >= 'a' && ch <= 'z') ||
                                (ch >= 'A' && ch <= 'Z') ||
                                ch == '.' || ch == '-' || ch == '_';
                            if (allowed && onlineAddress.size() < 64)
                            {
                                onlineAddress.push_back(static_cast<char>(ch));
                            }
                            ch = GetCharPressed();
                        }
                        if (IsKeyPressed(KEY_BACKSPACE) && !onlineAddress.empty())
                        {
                            onlineAddress.pop_back();
                        }
                    }

                    std::string status;
                    if (onlineHost)
                    {
                        status = onlinePeer.IsConnected()
                            ? "CLIENT CONNECTED - starting game..."
                            : "HOSTING on port 7777 - waiting for another player...";
                    }
                    else if (onlineClient)
                    {
                        status = onlinePeer.IsConnected()
                            ? "CONNECTED - waiting for host to start..."
                            : ("CONNECTING to " + onlineAddress + "...");
                    }

                    std::vector<std::string> localIps;
                    if (onlineHost)
                    {
                        localIps = GetLocalIPv4Addresses();
                        if (localIps.empty()) localIps.push_back("127.0.0.1");
                    }

                    const int action = DrawOnline(screen_width, screen_height,
                                                  onlineAddress, localIps, status,
                                                  onlineHost, onlineClient, onlineError);
                    if (action == 1 && !onlineHost && !onlineClient)
                    {
                        onlineError.clear();
                        onlinePeer.Close();
                        if (onlinePeer.Listen(kDefaultOnlinePort))
                        {
                            onlineHost = true;
                        }
                        else
                        {
                            onlineError = onlinePeer.GetError();
                            onlinePeer.Close();
                        }
                    }
                    else if (action == 2 && !onlineHost && !onlineClient)
                    {
                        onlineError.clear();
                        if (onlineAddress.empty()) onlineAddress = "127.0.0.1";
                        onlinePeer.Close();
                        if (onlinePeer.StartConnect(onlineAddress, kDefaultOnlinePort))
                        {
                            onlineClient = true;
                        }
                        else
                        {
                            onlineError = onlinePeer.GetError();
                            onlinePeer.Close();
                        }
                    }
                    else if (action == 3)
                    {
                        onlinePeer.Close();
                        onlineHost = false;
                        onlineClient = false;
                        onlineError.clear();
                        screen = Screen::Menu;
                    }
                }
            }
        }
        else
        {
            if ((onlineHost || onlineClient) && !onlinePeer.IsConnected() && !onlinePeer.IsConnecting())
            {
                onlineError = onlinePeer.HasError() ? onlinePeer.GetError() : "Connection closed by the other player.";
                onlinePeer.Close();
                onlineHost = false;
                onlineClient = false;
                game.reset();
                screen = Screen::Online;
                gamecursor::SetVisible(true);
            }
            else if (IsKeyPressed(KEY_ESCAPE))
            {
                if (onlineHost || onlineClient)
                {
                    onlinePeer.Close();
                    onlineHost = false;
                    onlineClient = false;
                    onlineError.clear();
                }
                game.reset();
                screen = Screen::Menu;
                gamecursor::SetVisible(true);
            }
            else
            {
                const GameMode mode = game->GetMode();
                const ControlScheme control = game->GetControl();

                // Client receives the authoritative view from the host before
                // evaluating timers/inputs for this frame.
                if (onlineClient)
                {
                    uint8_t msgType = 0;
                    std::vector<uint8_t> payload;
                    while (onlinePeer.PopMessage(msgType, payload))
                    {
                        if (msgType == static_cast<uint8_t>(NetMessageType::Snapshot))
                        {
                            OnlineSnapshot snap;
                            if (netproto::DeserializeSnapshot(payload.data(), payload.size(), snap))
                            {
                                lastOnlineSnapshot = snap;
                                game->ApplyNetworkSnapshot(snap);
                                p1ColorIndex = std::clamp(static_cast<int>(snap.p1ColorIndex), 0, 6);
                                p2ColorIndex = std::clamp(static_cast<int>(snap.p2ColorIndex), 0, 6);
                                player.SetColor(kRoomColorPalette[p1ColorIndex]);
                                player2.SetColor(kRoomColorPalette[p2ColorIndex]);
                            }
                        }
                    }
                    timeUp = lastOnlineSnapshot.timeUp != 0;
                    elapsedTime = lastOnlineSnapshot.elapsedTime;
                    timeAttackDuration = lastOnlineSnapshot.timeAttackDuration;
                    timeAttackRemaining = lastOnlineSnapshot.timeLeft;
                }

                bool active = !game->IsWon() && !game->IsLost() && !timeUp;
                if (onlineClient)
                {
                    // The host owns the clock; the guest only mirrors snapshots.
                    active = false;
                }
                else if (mode == GameMode::TimeAttack && active)
                {
                    const double remainingBefore = (startTime + timeAttackDuration) - GetTime();
                    if (remainingBefore <= 0.0)
                    {
                        timeAttackRemaining = 0.0;
                        timeUp = true;
                        active = false;
                    }
                    else
                    {
                        timeAttackRemaining = remainingBefore;
                    }
                }

                game->SetInputEnabled(active);

                if (onlineHost)
                {
                    uint8_t msgType = 0;
                    std::vector<uint8_t> payload;
                    while (onlinePeer.PopMessage(msgType, payload))
                    {
                        if (msgType == static_cast<uint8_t>(NetMessageType::Action) && !payload.empty())
                        {
                            const uint8_t action = payload[0];
                            if (action <= static_cast<uint8_t>(NetAction::Rotate))
                            {
                                game->ApplyRemoteAction(static_cast<int>(action));
                            }
                        }
                    }
                }

                game->Update();

                if (onlineClient && onlinePeer.IsConnected() &&
                    !game->IsWon() && !game->IsLost() && !timeUp)
                {
                    auto sendAction = [&](NetAction action) {
                        const uint8_t byte = static_cast<uint8_t>(action);
                        onlinePeer.Send(static_cast<uint8_t>(NetMessageType::Action), &byte, 1);
                    };
                    if (IsKeyPressed(p2Keys.up)) sendAction(NetAction::Up);
                    else if (IsKeyPressed(p2Keys.down)) sendAction(NetAction::Down);
                    else if (IsKeyPressed(p2Keys.left)) sendAction(NetAction::Left);
                    else if (IsKeyPressed(p2Keys.right)) sendAction(NetAction::Right);
                    if (IsKeyPressed(p2Keys.rotate)) sendAction(NetAction::Rotate);
                }

                if (!timeUp && !game->IsWon() && IsKeyPressed(KEY_S))
                {
                    std::time_t now = std::time(nullptr);
                    std::tm tmBuf{};
                    if (std::tm *local = std::localtime(&now))
                    {
                        tmBuf = *local;
                    }
                    char stamp[64];
                    std::strftime(stamp, sizeof(stamp), "level_%Y-%m-%d_%H-%M-%S", &tmBuf);

                    const std::filesystem::path dir = levelio::GameDirectory();
                    std::filesystem::path path = dir / (std::string(stamp) + ".rooms");
                    std::error_code ec;
                    int suffix = 2;
                    while (std::filesystem::exists(path, ec))
                    {
                        path = dir / (std::string(stamp) + "_" + std::to_string(suffix) + ".rooms");
                        suffix++;
                        ec.clear();
                    }

                    if (levelio::SaveLevel(path, game->GetLevelSpec(),
                                           static_cast<int>(game->GetDifficulty())))
                    {
                        webplatform::SyncPersistence();
                        saveToast = "SAVED: " + path.filename().string();
                    }
                    else
                    {
                        saveToast = "SAVE FAILED";
                    }
                    saveToastUntil = GetTime() + 3.0;
                }

                if (!onlineClient)
                {
                    if (mode == GameMode::Sprint)
                    {
                        if (!game->IsWon() && !game->IsLost())
                        {
                            elapsedTime = GetTime() - startTime;
                        }
                        else if (!wonHandled)
                        {
                            wonHandled = true;
                            elapsedTime = GetTime() - startTime;

                            if (game->IsWon())
                            {
                                const int size = game->GetSize();
                                const int diff = static_cast<int>(game->GetDifficulty());
                                if (bestTimes[size][diff] < 0.0 || elapsedTime < bestTimes[size][diff])
                                {
                                    bestTimes[size][diff] = elapsedTime;
                                    SaveBestTimes(bestTimes);
                                }
                            }
                        }
                    }
                    else if (mode == GameMode::TimeAttack)
                    {
                        if ((game->IsWon() || game->IsLost()) && !wonHandled)
                        {
                            wonHandled = true;
                            timeAttackRemaining = std::max(0.0, (startTime + timeAttackDuration) - GetTime());
                        }
                        else if (!game->IsWon() && !game->IsLost() && !timeUp)
                        {
                            timeAttackRemaining = (startTime + timeAttackDuration) - GetTime();
                            if (timeAttackRemaining <= 0.0)
                            {
                                timeAttackRemaining = 0.0;
                                timeUp = true;
                            }
                        }
                    }
                }

                if (onlineHost && onlinePeer.IsConnected())
                {
                    OnlineSnapshot snap = game->BuildSnapshot(onlineRoundId);
                    snap.p1ColorIndex = static_cast<uint8_t>(std::clamp(p1ColorIndex, 0, 6));
                    snap.p2ColorIndex = static_cast<uint8_t>(std::clamp(p2ColorIndex, 0, 6));
                    snap.elapsedTime = static_cast<float>(elapsedTime);
                    snap.timeLeft = static_cast<float>(timeAttackRemaining);
                    snap.timeAttackDuration = static_cast<float>(timeAttackDuration);
                    snap.timeUp = timeUp ? 1 : 0;
                    const std::vector<uint8_t> payload = netproto::SerializeSnapshot(snap);
                    onlinePeer.Send(static_cast<uint8_t>(NetMessageType::Snapshot), payload);
                }

                if (game->IsPlayer1Alive())
                {
                    player.DrawPlayer();
                }
                if (game->HasSecondPlayer() && game->IsPlayer2Alive())
                {
                    player2.DrawPlayer();
                }

                // HUD
                const int size = game->GetSize();
                const int diff = static_cast<int>(game->GetDifficulty());

                if (mode == GameMode::Sprint)
                {
                    DrawText(TextFormat("TIME: %.2f s", elapsedTime), 30, 25, 38, WHITE);

                    char bestText[128];
                    if (bestTimes[size][diff] >= 0.0)
                    {
                        snprintf(bestText, sizeof(bestText), "BEST (%dx%d %s): %.2f s",
                                 size, size, kDifficultyLabels[diff], bestTimes[size][diff]);
                    }
                    else
                    {
                        snprintf(bestText, sizeof(bestText), "BEST (%dx%d %s): --",
                                 size, size, kDifficultyLabels[diff]);
                    }
                    DrawText(bestText, screen_width - MeasureText(bestText, 28) - 30, 30, 28, LIGHTGRAY);
                }
                else if (mode == GameMode::TimeAttack)
                {
                    const Color timeColor = (timeAttackRemaining <= 5.0) ? RED : WHITE;
                    DrawText(TextFormat("TIME LEFT: %.2f s", timeAttackRemaining), 30, 25, 38, timeColor);

                    char modeText[96];
                    snprintf(modeText, sizeof(modeText), "TIME ATTACK %ds  |  LEVEL: %dx%d %s",
                             static_cast<int>(timeAttackDuration), size, size, kDifficultyLabels[diff]);
                    DrawText(modeText, screen_width - MeasureText(modeText, 28) - 30, 30, 28, LIGHTGRAY);
                }
                else
                {
                    DrawText("FREE MODE", 30, 25, 38, WHITE);

                    char infoText[96];
                    snprintf(infoText, sizeof(infoText), "LEVEL: %dx%d  %s",
                             size, size, kDifficultyLabels[diff]);
                    DrawText(infoText, screen_width - MeasureText(infoText, 28) - 30, 30, 28, LIGHTGRAY);
                }

                // Bonus timers sit under the main timer and cycle through rainbow colors.
                if (mode != GameMode::Free)
                {
                    float bonusY = 78.0f;
                    if (game->HasOpenBonus())
                    {
                        const char *bonusText = TextFormat("BONUS :)  %.1f s", game->OpenBonusTimeLeft());
                        DrawText(bonusText, 30, static_cast<int>(bonusY), 30, RainbowColor(GetTime()));
                        bonusY += 38.0f;
                    }
                    if (game->HasColorBonus())
                    {
                        const char *bonusText = TextFormat("BONUS X  %.1f s", game->ColorBonusTimeLeft());
                        DrawText(bonusText, 30, static_cast<int>(bonusY), 30, RainbowColor(GetTime() + 1.7f));
                        bonusY += 38.0f;
                    }
                }

                char hint[512];
                if (onlineClient)
                {
                    snprintf(hint, sizeof(hint),
                             "ONLINE GUEST (YOU = P2): %s/%s/%s/%s move + %s rotate   |   ESC: leave online game",
                             KeyDisplayName(p2Keys.up), KeyDisplayName(p2Keys.down),
                             KeyDisplayName(p2Keys.left), KeyDisplayName(p2Keys.right),
                             KeyDisplayName(p2Keys.rotate));
                }
                else
                {
                    if (control == ControlScheme::Mouse)
                    {
                        snprintf(hint, sizeof(hint), "P1: mouse move + LMB rotate");
                    }
                    else
                    {
                        snprintf(hint, sizeof(hint), "P1: %s/%s/%s/%s move + %s rotate",
                                 KeyDisplayName(p1Keys.up), KeyDisplayName(p1Keys.down),
                                 KeyDisplayName(p1Keys.left), KeyDisplayName(p1Keys.right),
                                 KeyDisplayName(p1Keys.rotate));
                    }
                    if (onlineHost)
                    {
                        strncat(hint, "   |   ONLINE HOST: P2 is controlled by the guest",
                                sizeof(hint) - strlen(hint) - 1);
                    }
                    else if (game->HasSecondPlayer())
                    {
                        char p2Hint[220];
                        snprintf(p2Hint, sizeof(p2Hint), "   |   P2: %s/%s/%s/%s move + %s rotate",
                                 KeyDisplayName(p2Keys.up), KeyDisplayName(p2Keys.down),
                                 KeyDisplayName(p2Keys.left), KeyDisplayName(p2Keys.right),
                                 KeyDisplayName(p2Keys.rotate));
                        strncat(hint, p2Hint, sizeof(hint) - strlen(hint) - 1);
                    }
                    if (mode == GameMode::Free)
                    {
                        strncat(hint, "   |   RMB: new layout   |   Q/W: resize", sizeof(hint) - strlen(hint) - 1);
                    }
                    if (onlineHost)
                    {
                        strncat(hint, "   |   S: save   |   ESC: close online game",
                                sizeof(hint) - strlen(hint) - 1);
                    }
                    else
                    {
                        strncat(hint, "   |   S: save   |   ESC: menu", sizeof(hint) - strlen(hint) - 1);
                    }
                }
                DrawText(hint, 30, screen_height - 42, 24, GRAY);

                if (!saveToast.empty() && GetTime() < saveToastUntil)
                {
                    DrawText(saveToast.c_str(), 30, screen_height - 84, 26, GOLD);
                }

                if (game->IsWon() || game->IsLost() || timeUp)
                {
                    gamecursor::SetVisible(true);
                    DrawRectangle(0, 0, screen_width, screen_height, Color{ 0, 0, 0, 160 });

                    const bool won = game->IsWon();
                    const char *goText = won ? "YOU WON!" : "GAME OVER";
                    if (won && game->HasSecondPlayer())
                    {
                        goText = (game->GetWinner() == 2) ? "PLAYER 2 WON!" : "PLAYER 1 WON!";
                    }
                    const Color goColor = won ? GOLD : RED;
                    const int goFont = 96;
                    DrawText(goText,
                             (screen_width - MeasureText(goText, goFont)) / 2,
                             screen_height / 2 - 230,
                             goFont, goColor);

                    bool hasResult = false;
                    char resultText[128] = {};
                    if (won && mode == GameMode::Sprint)
                    {
                        snprintf(resultText, sizeof(resultText), "Your time: %.2f s", elapsedTime);
                        hasResult = true;
                    }
                    else if (won && mode == GameMode::TimeAttack)
                    {
                        snprintf(resultText, sizeof(resultText), "Time left: %.2f s", timeAttackRemaining);
                        hasResult = true;
                    }
                    if (hasResult)
                    {
                        DrawText(resultText,
                                 (screen_width - MeasureText(resultText, 40)) / 2,
                                 screen_height / 2 - 115,
                                 40, LIGHTGRAY);
                    }

                    if (onlineClient)
                    {
                        const char *waitText = "Waiting for host...";
                        DrawText(waitText,
                                 (screen_width - MeasureText(waitText, 48)) / 2,
                                 static_cast<int>(screen_height / 2.0f - 55.0f),
                                 48, WHITE);
                        const char *leaveText = "Press ESC to leave the online game";
                        DrawText(leaveText,
                                 (screen_width - MeasureText(leaveText, 28)) / 2,
                                 static_cast<int>(screen_height / 2.0f + 20.0f),
                                 28, LIGHTGRAY);
                    }
                    else
                    {
                        const char *tryText = "Try again?";
                        const float tryY = hasResult
                            ? (screen_height / 2.0f - 45.0f)
                            : (screen_height / 2.0f - 75.0f);
                        DrawText(tryText,
                                 (screen_width - MeasureText(tryText, 48)) / 2,
                                 static_cast<int>(tryY),
                                 48, WHITE);

                        const float btnW = 220.0f;
                        const float btnH = 84.0f;
                        const float btnGap = 80.0f;
                        const float buttonsY = screen_height / 2.0f + 25.0f;
                        Rectangle yesRect = { screen_width / 2.0f - btnW - (btnGap / 2.0f), buttonsY, btnW, btnH };
                        Rectangle noRect  = { screen_width / 2.0f + (btnGap / 2.0f), buttonsY, btnW, btnH };

                        const bool yesClicked = DrawButton(yesRect, "YES", false, 38);
                        const bool noClicked = DrawButton(noRect, "NO", false, 38);

                        if (yesClicked)
                        {
                            const auto currentDiff = game->GetDifficulty();
                            const auto currentControl = game->GetControl();
                            const auto currentMode = game->GetMode();
                            const bool hadSecondPlayer = game->HasSecondPlayer();
                            const int currentSize = game->GetSize();
                            const bool currentBonuses = game->HasBonusesEnabled();
                            const int currentColorCount = game->GetColorCount();
                            Player *second = hadSecondPlayer ? &player2 : nullptr;

                            // "Try again" always rolls a fresh layout with the
                            // same size/mode/settings instead of replaying the
                            // just-finished level.
                            game = std::make_unique<Game>(currentSize, screen_width, screen_height, &player,
                                                          currentDiff, currentControl, currentMode,
                                                          p1Keys, p2Keys, second,
                                                          twinStartEnabled, minotaurCount,
                                                          currentBonuses, currentColorCount);
                            if (onlineHost)
                            {
                                game->SetRemotePlayer2(true);
                                onlineRoundId++;
                            }
                            resetRunState(currentMode);
                        }
                        else if (noClicked)
                        {
                            if (onlineHost)
                            {
                                onlinePeer.Close();
                                onlineHost = false;
                                onlineClient = false;
                                onlineError.clear();
                            }
                            game.reset();
                            screen = Screen::Menu;
                            gamecursor::SetVisible(true);
                        }
                    }
                }
            }
        }

        vdisplay::EndVirtualView();
        vdisplay::Present(virtualTarget.texture);
        EndDrawing();
    }

    // De-Initialization
    //--------------------------------------------------------------------------------------
    UnloadRenderTexture(virtualTarget);
    UnloadRenderTexture(riverTexture);
    CloseWindow(); // Close window and OpenGL context
    //--------------------------------------------------------------------------------------

    return 0;
}
