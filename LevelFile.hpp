#ifndef LEVEL_FILE_HPP
#define LEVEL_FILE_HPP

#include <algorithm>
#include <filesystem>
#include <fstream>
#include <string>
#include <vector>
#include <raylib.h>
#include "LevelGenerator.hpp"

namespace levelio {

inline constexpr const char *kLevelExtension = ".rooms";

inline std::filesystem::path GameDirectory() {
#ifdef __EMSCRIPTEN__
    // Persistent IDBFS mount created by WebPlatform.hpp.
    std::error_code ec;
    std::filesystem::path dir("/rooms_data");
    std::filesystem::create_directories(dir, ec);
    return dir;
#else
    const char *appDir = GetApplicationDirectory();
    std::error_code ec;
    std::filesystem::path dir;
    if (appDir != nullptr && appDir[0] != '\0') {
        dir = std::filesystem::path(appDir);
    }
    if (dir.empty()) {
        dir = std::filesystem::current_path(ec);
    }
    return dir;
#endif
}

inline bool HasRoomsExtension(const std::filesystem::path &path) {
    return path.extension() == kLevelExtension;
}

inline std::vector<std::filesystem::path> ListSavedLevels(const std::filesystem::path &directory) {
    std::vector<std::filesystem::path> result;
    std::error_code ec;
    if (!std::filesystem::exists(directory, ec) || !std::filesystem::is_directory(directory, ec)) {
        return result;
    }

    for (const auto &entry : std::filesystem::directory_iterator(directory, ec)) {
        if (ec) break;
        std::error_code fileEc;
        if (!entry.is_regular_file(fileEc)) continue;
        const std::filesystem::path &path = entry.path();
        // Only files with the .rooms extension are ever listed/read.
        if (!HasRoomsExtension(path)) continue;
        result.push_back(path);
    }

    std::sort(result.begin(), result.end(),
              [](const std::filesystem::path &a, const std::filesystem::path &b) {
                  return a.filename().string() > b.filename().string();
              });
    return result;
}

inline bool SaveLevel(const std::filesystem::path &path,
                      const levelgen::LevelSpec &spec,
                      int difficulty) {
    if (!HasRoomsExtension(path)) return false;
    if (spec.size < 3 || spec.size > 10) return false;
    const int roomCount = spec.size * spec.size;
    if (spec.rooms.size() != static_cast<size_t>(roomCount)) return false;
    if (spec.spawnIndex < 0 || spec.spawnIndex >= roomCount) return false;
    if (spec.starIndex < 0 || spec.starIndex >= roomCount) return false;

    std::ofstream out(path, std::ios::binary | std::ios::trunc);
    if (!out) return false;

    int bonusSmiley = spec.bonusSmileyIndex;
    int bonusX = spec.bonusXIndex;
    auto validBonus = [&](int idx, int other) {
        return idx >= 0 && idx < roomCount &&
               idx != spec.spawnIndex && idx != spec.starIndex && idx != other;
    };
    if (!validBonus(bonusSmiley, bonusX)) {
        for (int i = 0; i < roomCount; i++) {
            if (i != spec.spawnIndex && i != spec.starIndex && i != bonusX) {
                bonusSmiley = i;
                break;
            }
        }
    }
    if (!validBonus(bonusX, bonusSmiley)) {
        for (int i = 0; i < roomCount; i++) {
            if (i != spec.spawnIndex && i != spec.starIndex && i != bonusSmiley) {
                bonusX = i;
                break;
            }
        }
    }

    out << "ROOMS_LEVEL 2\n";
    out << "size " << spec.size << "\n";
    out << "difficulty " << difficulty << "\n";
    out << "spawn " << (spec.spawnIndex / spec.size) << " "
        << (spec.spawnIndex % spec.size) << "\n";
    out << "star " << (spec.starIndex / spec.size) << " "
        << (spec.starIndex % spec.size) << "\n";
    out << "bonus 0 " << (bonusSmiley / spec.size) << " "
        << (bonusSmiley % spec.size) << "\n";
    out << "bonus 1 " << (bonusX / spec.size) << " "
        << (bonusX % spec.size) << "\n";
    out << "rooms " << roomCount << "\n";
    for (int row = 0; row < spec.size; row++) {
        for (int col = 0; col < spec.size; col++) {
            const levelgen::RoomSpec &room = spec.rooms[row * spec.size + col];
            out << "room " << row << " " << col << " "
                << static_cast<int>(room.color) << " "
                << static_cast<int>(room.doors) << "\n";
        }
    }
    return static_cast<bool>(out);
}

inline bool LoadLevel(const std::filesystem::path &path,
                      levelgen::LevelSpec &outSpec,
                      int &outDifficulty) {
    // Refuse to open anything that is not a .rooms file.
    if (!HasRoomsExtension(path)) return false;

    std::ifstream in(path, std::ios::binary);
    if (!in) return false;

    std::string token;
    int version = 0;
    if (!(in >> token) || token != "ROOMS_LEVEL") return false;
    if (!(in >> version) || version < 1 || version > 2) return false;

    int size = 0;
    int difficulty = 0;
    int spawnRow = 0, spawnCol = 0;
    int starRow = 0, starCol = 0;
    int roomsCount = 0;

    if (!(in >> token) || token != "size" || !(in >> size)) return false;
    if (size < 3 || size > 10) return false;
    if (!(in >> token) || token != "difficulty" || !(in >> difficulty)) return false;
    if (difficulty < 0 || difficulty > 2) return false;
    if (!(in >> token) || token != "spawn" || !(in >> spawnRow >> spawnCol)) return false;
    if (spawnRow < 0 || spawnRow >= size || spawnCol < 0 || spawnCol >= size) return false;
    if (!(in >> token) || token != "star" || !(in >> starRow >> starCol)) return false;
    if (starRow < 0 || starRow >= size || starCol < 0 || starCol >= size) return false;

    int bonusSmileyRow = -1, bonusSmileyCol = -1;
    int bonusXRow = -1, bonusXCol = -1;
    if (version >= 2) {
        for (int i = 0; i < 2; i++) {
            int kind = -1, row = -1, col = -1;
            if (!(in >> token) || token != "bonus") return false;
            if (!(in >> kind >> row >> col)) return false;
            if (row < 0 || row >= size || col < 0 || col >= size) return false;
            if (kind == 0) {
                bonusSmileyRow = row;
                bonusSmileyCol = col;
            } else if (kind == 1) {
                bonusXRow = row;
                bonusXCol = col;
            } else {
                return false;
            }
        }
    }

    if (!(in >> token) || token != "rooms" || !(in >> roomsCount)) return false;
    if (roomsCount != size * size) return false;

    levelgen::LevelSpec spec;
    spec.size = size;
    spec.rooms.resize(static_cast<size_t>(roomsCount));
    std::vector<unsigned char> seen(static_cast<size_t>(roomsCount), 0);

    for (int i = 0; i < roomsCount; i++) {
        int row = 0, col = 0, color = 0, doors = 0;
        if (!(in >> token) || token != "room") return false;
        if (!(in >> row >> col >> color >> doors)) return false;
        if (row < 0 || row >= size || col < 0 || col >= size) return false;
        if (color < 0 || color > 6 || doors < 0 || doors > 15) return false;

        const int idx = row * size + col;
        if (seen[idx]) return false;
        seen[idx] = 1;
        spec.rooms[idx].color = static_cast<unsigned char>(color);
        spec.rooms[idx].doors = static_cast<unsigned char>(doors);
    }

    for (unsigned char s : seen) {
        if (!s) return false;
    }

    spec.spawnIndex = spawnRow * size + spawnCol;
    spec.starIndex = starRow * size + starCol;

    if (version >= 2) {
        const int smileyIdx = bonusSmileyRow * size + bonusSmileyCol;
        const int xIdx = bonusXRow * size + bonusXCol;
        if (smileyIdx == xIdx || smileyIdx == spec.spawnIndex || smileyIdx == spec.starIndex ||
            xIdx == spec.spawnIndex || xIdx == spec.starIndex) {
            return false;
        }
        spec.bonusSmileyIndex = smileyIdx;
        spec.bonusXIndex = xIdx;
    }

    // The spawn room must have at least one opening (same invariant as generator).
    if (spec.rooms[spec.spawnIndex].doors == 0) return false;

    outSpec = spec;
    outDifficulty = difficulty;
    return true;
}

} // namespace levelio

#endif
