#include <raylib.h>
#include <raymath.h>
#include <rlgl.h>
#include <iostream>
#include <ctime>
#include "Room.hpp"
#include "Game.hpp"
#include "Player.hpp"

using namespace std;

//------------------------------------------------------------------------------------
// Program main entry point
//------------------------------------------------------------------------------------
int main(void)
{
    // Initialization
    //--------------------------------------------------------------------------------------
    const int screenWidth = 1920;
    const int screenHeight = 1080;

    srand(time(NULL));
    Player player;
    Game Game(5, screenWidth, screenHeight, &player);
    InitWindow(screenWidth, screenHeight, "Rooms - prototype");
    SetTargetFPS(60);               // Set our game to run at 60 frames-per-second
    SetConfigFlags(FLAG_VSYNC_HINT);  // lepsza synchronizacja na macOS
    while (!WindowShouldClose())    // Detect window close button or ESC key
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
    CloseWindow();        // Close window and OpenGL context
    //--------------------------------------------------------------------------------------

    return 0;
}
