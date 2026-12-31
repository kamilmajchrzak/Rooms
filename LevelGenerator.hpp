#ifndef LEVEL_GENERATOR_HPP
#define LEVEL_GENERATOR_HPP

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <random>
#include <vector>

namespace levelgen {

enum class Difficulty {
    Easy = 0,
    Medium = 1,
    Hard = 2
};

// Door sides bit order: 0 = NORTH, 1 = EAST, 2 = SOUTH, 3 = WEST.
inline int RotateMask(int mask, int steps) {
    steps &= 3;
    if (steps == 0) return mask;
    return ((mask << steps) | (mask >> (4 - steps))) & 0xF;
}

inline int OppositeSide(int side) {
    return (side + 2) & 3;
}

struct RoomSpec {
    unsigned char color = 0; // 0..6
    unsigned char doors = 0; // 4-bit mask N,E,S,W
};

struct LevelSpec {
    int size = 5;
    std::vector<RoomSpec> rooms; // index = row * size + col
    int spawnIndex = 0;
    int starIndex = 0;
    int bonusSmileyIndex = -1; // -1 = assign randomly on load/generation
    int bonusXIndex = -1;
};

struct SolveMetrics {
    bool solvable = false;
    int actions = -1;     // shortest number of actions (moves + rotations)
    int moves = -1;
    int rotations = -1;   // rotations along the found shortest action path
    int openRooms = 0;    // rooms reachable from spawn without any rotation
    int totalRooms = 0;
    int exploredStates = 0;
};

inline SolveMetrics Solve(const LevelSpec& level) {
    SolveMetrics result;
    const int size = level.size;
    const int roomCount = size * size;
    result.totalRooms = roomCount;
    if (roomCount <= 0 || level.rooms.size() != static_cast<size_t>(roomCount)) return result;

    // Compact the actually used colors to groups 0..k-1.
    int colorToGroup[7];
    for (int i = 0; i < 7; i++) colorToGroup[i] = -1;
    int groupCount = 0;
    std::vector<unsigned char> groupOfRoom(roomCount);
    for (int i = 0; i < roomCount; i++) {
        int color = level.rooms[i].color % 7;
        if (colorToGroup[color] < 0) colorToGroup[color] = groupCount++;
        groupOfRoom[i] = static_cast<unsigned char>(colorToGroup[color]);
    }

    const int shift = 2 * groupCount;
    const int pow4 = 1 << shift;

    // Precompute neighbors for each room and each side.
    std::vector<std::array<int, 4>> neighbors(roomCount);
    for (int i = 0; i < roomCount; i++) {
        const int row = i / size;
        const int col = i % size;
        neighbors[i][0] = (row > 0) ? (i - size) : -1;            // NORTH
        neighbors[i][1] = (col + 1 < size) ? (i + 1) : -1;         // EAST
        neighbors[i][2] = (row + 1 < size) ? (i + size) : -1;      // SOUTH
        neighbors[i][3] = (col > 0) ? (i - 1) : -1;                // WEST
    }

    // Cheap metric: rooms reachable from spawn using zero rotations.
    {
        std::vector<unsigned char> visited(roomCount, 0);
        std::vector<int> queue;
        queue.reserve(roomCount);
        queue.push_back(level.spawnIndex);
        visited[level.spawnIndex] = 1;
        int head = 0;
        while (head < static_cast<int>(queue.size())) {
            const int room = queue[head++];
            const int mask = level.rooms[room].doors;
            for (int s = 0; s < 4; s++) {
                if ((mask & (1 << s)) == 0) continue;
                const int nb = neighbors[room][s];
                if (nb < 0 || visited[nb]) continue;
                if (level.rooms[nb].doors & (1 << OppositeSide(s))) {
                    visited[nb] = 1;
                    queue.push_back(nb);
                }
            }
        }
        result.openRooms = static_cast<int>(queue.size());
    }

    const int stateCount = roomCount * pow4;
    const int startState = (level.spawnIndex << shift);
    std::vector<int32_t> parent(stateCount, -2);
    std::vector<uint8_t> parentAction(stateCount, 0);
    std::vector<int32_t> queue;
    queue.reserve(static_cast<size_t>(stateCount));
    queue.push_back(startState);
    parent[startState] = -1;

    int goalState = -1;
    size_t head = 0;
    while (head < queue.size()) {
        const int state = queue[head++];
        const int room = state >> shift;
        const int rotCode = state & (pow4 - 1);

        if (room == level.starIndex) {
            goalState = state;
            break;
        }

        const int group = groupOfRoom[room];
        const int curRot = (rotCode >> (2 * group)) & 3;
        const int curMask = RotateMask(level.rooms[room].doors, curRot);

        // Moves through open, aligned doors.
        for (int s = 0; s < 4; s++) {
            if ((curMask & (1 << s)) == 0) continue;
            const int nb = neighbors[room][s];
            if (nb < 0) continue;
            const int nbGroup = groupOfRoom[nb];
            const int nbRot = (rotCode >> (2 * nbGroup)) & 3;
            const int nbMask = RotateMask(level.rooms[nb].doors, nbRot);
            if ((nbMask & (1 << OppositeSide(s))) == 0) continue;

            const int next = (nb << shift) | rotCode;
            if (parent[next] == -2) {
                parent[next] = state;
                parentAction[next] = 0;
                queue.push_back(next);
            }
        }

        // Rotate the color group of the room the player currently stands in.
        const int nextRot = (curRot + 1) & 3;
        const int rotMaskBits = 3 << (2 * group);
        const int nextRotCode = (rotCode & ~rotMaskBits) | (nextRot << (2 * group));
        const int next = (room << shift) | nextRotCode;
        if (parent[next] == -2) {
            parent[next] = state;
            parentAction[next] = 1;
            queue.push_back(next);
        }
    }

    result.exploredStates = static_cast<int>(queue.size());
    if (goalState < 0) return result;

    int actions = 0;
    int rotations = 0;
    for (int s = goalState; parent[s] != -1; s = parent[s]) {
        actions++;
        if (parentAction[s] == 1) rotations++;
    }

    result.solvable = true;
    result.actions = actions;
    result.rotations = rotations;
    result.moves = actions - rotations;
    return result;
}

namespace detail {

struct DifficultyParams {
    int colorCount;
    double doorProbability;
    int minDoors;
    int maxAttempts;
};

inline DifficultyParams ParamsFor(Difficulty d) {
    // Every level uses the full 7-color palette (same colors as before).
    switch (d) {
        case Difficulty::Easy:   return { 7, 0.75, 2, 120 };
        case Difficulty::Medium: return { 7, 0.55, 1, 220 };
        case Difficulty::Hard:   return { 7, 0.42, 1, 320 };
    }
    return { 7, 0.75, 2, 120 };
}

inline bool HardStarPattern(const LevelSpec& level) {
    if (level.size <= 0 || level.rooms.empty()) return false;
    if (level.starIndex < 0 ||
        level.starIndex >= static_cast<int>(level.rooms.size())) return false;

    const int size = level.size;
    const int starRow = level.starIndex / size;
    const int starCol = level.starIndex % size;
    auto inBounds = [size](int row, int col) {
        return row >= 0 && row < size && col >= 0 && col < size;
    };
    auto doorCount = [&level, size](int row, int col) {
        return __builtin_popcount(static_cast<unsigned>(
            level.rooms[row * size + col].doors));
    };

    // 1) The star room itself has exactly one opening.
    if (doorCount(starRow, starCol) == 1) return true;

    // 2) Every room directly surrounding the star has one or two openings.
    bool surroundingOk = true;
    bool hasSurrounding = false;
    for (int dr = -1; dr <= 1 && surroundingOk; dr++) {
        for (int dc = -1; dc <= 1; dc++) {
            if (dr == 0 && dc == 0) continue;
            const int row = starRow + dr;
            const int col = starCol + dc;
            if (!inBounds(row, col)) continue;
            hasSurrounding = true;
            const int count = doorCount(row, col);
            if (count != 1 && count != 2) {
                surroundingOk = false;
                break;
            }
        }
    }
    if (hasSurrounding && surroundingOk) return true;

    // 3) Within up to two rows around the star, all surrounding rooms have
    // exactly one opening.
    for (int dr = -2; dr <= 2; dr++) {
        for (int dc = -2; dc <= 2; dc++) {
            if (dr == 0 && dc == 0) continue;
            const int row = starRow + dr;
            const int col = starCol + dc;
            if (!inBounds(row, col)) continue;
            if (doorCount(row, col) != 1) return false;
        }
    }
    return true;
}

inline bool Accept(Difficulty d, const SolveMetrics& m) {
    if (!m.solvable) return false;
    const float openFraction = m.totalRooms > 0
        ? static_cast<float>(m.openRooms) / static_cast<float>(m.totalRooms)
        : 0.0f;

    switch (d) {
        case Difficulty::Easy:
            return m.rotations <= 1 && openFraction >= 0.45f;
        case Difficulty::Medium:
            return m.rotations >= 2 && m.rotations <= 4 && openFraction >= 0.20f;
        case Difficulty::Hard:
            return (m.rotations >= 5)
                || (m.rotations >= 4 && openFraction <= 0.50f)
                || (m.rotations >= 3 && openFraction <= 0.30f);
    }
    return false;
}

inline int Score(Difficulty d, const SolveMetrics& m) {
    const float openFraction = m.totalRooms > 0
        ? static_cast<float>(m.openRooms) / static_cast<float>(m.totalRooms)
        : 0.0f;
    switch (d) {
        case Difficulty::Easy:
            return (m.rotations * 100) + static_cast<int>((1.0f - openFraction) * 100.0f);
        case Difficulty::Medium:
            return (std::abs(m.rotations - 3) * 100) + static_cast<int>(std::fabs(openFraction - 0.5f) * 100.0f);
        case Difficulty::Hard: {
            const int cappedRot = std::min(m.rotations, 9);
            return ((9 - cappedRot) * 100) + static_cast<int>(openFraction * 100.0f);
        }
    }
    return 0;
}

inline unsigned char RandomDoorMask(std::mt19937& rng, double probability, int minDoors) {
    std::uniform_real_distribution<double> dist(0.0, 1.0);
    int mask = 0;
    for (int s = 0; s < 4; s++) {
        if (dist(rng) < probability) mask |= (1 << s);
    }
    while (__builtin_popcount(static_cast<unsigned>(mask)) < minDoors) {
        const int s = static_cast<int>(rng() % 4);
        mask |= (1 << s);
    }
    return static_cast<unsigned char>(mask);
}

} // namespace detail

inline LevelSpec GenerateLevel(int size, Difficulty difficulty, std::mt19937& rng,
                               int requestedColors = 7) {
    size = std::clamp(size, 3, 10);
    const detail::DifficultyParams params = detail::ParamsFor(difficulty);
    const int roomCount = size * size;
    const int colorCount = std::clamp(std::min(requestedColors, params.colorCount),
                                      1, std::min(params.colorCount, roomCount));

    LevelSpec best;
    bool hasBest = false;
    int bestScore = 1000000;

    for (int attempt = 0; attempt < params.maxAttempts; attempt++) {
        LevelSpec level;
        level.size = size;
        level.rooms.resize(roomCount);

        // Balanced random color assignment so all palette colors are present.
        std::vector<int> palette;
        palette.reserve(roomCount);
        for (int i = 0; i < roomCount; i++) {
            palette.push_back(i % colorCount);
        }
        std::shuffle(palette.begin(), palette.end(), rng);

        for (int i = 0; i < roomCount; i++) {
            level.rooms[i].color = static_cast<unsigned char>(palette[i]);
            level.rooms[i].doors = detail::RandomDoorMask(rng, params.doorProbability, params.minDoors);
        }

        // Place the player and the star on diagonally opposite corners so they
        // are always as far apart as possible, independent of difficulty.
        const int corners[4] = {
            0,
            size - 1,
            (size - 1) * size,
            roomCount - 1
        };
        const int spawnCorner = static_cast<int>(rng() % 4);
        level.spawnIndex = corners[spawnCorner];
        level.starIndex = corners[3 - spawnCorner];

        const SolveMetrics metrics = Solve(level);
        if (!metrics.solvable) continue;

        const bool hardStarOk = (difficulty != Difficulty::Hard) ||
                                detail::HardStarPattern(level);
        if (detail::Accept(difficulty, metrics) && hardStarOk) {
            return level;
        }

        int score = detail::Score(difficulty, metrics);
        if (difficulty == Difficulty::Hard && !hardStarOk) {
            // Prefer solvable boards that satisfy the HARD star-area rule over
            // ones that do not if no ideal candidate is found.
            score += 100000;
        }
        if (!hasBest || score < bestScore) {
            hasBest = true;
            bestScore = score;
            best = level;
        }
    }

    if (hasBest) return best;

    // Guaranteed-solvable fallback: open everything, opposite corners.
    LevelSpec fallback;
    fallback.size = size;
    fallback.rooms.resize(roomCount);
    for (int i = 0; i < roomCount; i++) {
        fallback.rooms[i].color = static_cast<unsigned char>(i % colorCount);
        fallback.rooms[i].doors = 0xF;
    }
    fallback.spawnIndex = 0;
    fallback.starIndex = roomCount - 1;
    return fallback;
}

} // namespace levelgen

#endif
