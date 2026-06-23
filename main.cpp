#include <iostream>
#include <ctime>
#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include "Room.hpp"
#include "Game.hpp"
#include "Player.hpp"

using namespace std;

//------------------------------------------------------------------------------------
// Program main entry point
//------------------------------------------------------------------------------------
int main(void) {
    // Initialization
    //--------------------------------------------------------------------------------------
    constexpr int screen_width = 1920;
    constexpr int screen_height = 1080;

    srand(time(NULL));
    Player player;
    Game Game(5, screen_width, screen_height, &player);
    InitWindow(screen_width, screen_height, "Rooms - prototype");
    SetTargetFPS(60); // Set our game to run at 60 frames-per-second
    SetConfigFlags(FLAG_VSYNC_HINT); // lepsza synchronizacja na macOS
    while (!WindowShouldClose()) // Detect window close button or ESC key
    {
        // Draw
        //----------------------------------------------------------------------------------
        BeginDrawing();
        ClearBackground(BLACK);
        Game.Update();
        player.DrawPlayer();
        EndDrawing();
        //----------------------------------------------------------------------------------
    }
    // De-Initialization
    //--------------------------------------------------------------------------------------
    CloseWindow(); // Close window and OpenGL context
    //--------------------------------------------------------------------------------------

    return 0;
}
