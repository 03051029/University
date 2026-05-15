#include "raylib.h"

int main(void)
{
    InitWindow(800,600,"My First Game");
    SetTargetFPS(60);
    while(!WindowShouldClose())
    {
        BeginDrawing();
        ClearBackground(RAYWHITE);
        DrawText("Environment Ready!",350,280,20,BLACK);
        EndDrawing();
    }
    CloseWindow();
    return 0;
}