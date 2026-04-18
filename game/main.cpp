#include "raylib.h"
#include "Ball.h"
#include "Paddle.h"
#include "Brick.h"
#include <vector>

int main()
{
    const int screenWidth=800;
    const int screenHeight=600;
    InitWindow(screenWidth, screenHeight, "打砖快游戏");

    Ball ball({screenWidth/2,screenHeight/2},{3,3}, 10);
    Paddle paddle({screenWidth/2-50,screenHeight-50}, 100, 20);

    std::vector<Brick> bricks;
    int brickWidth=80, brickHeight=20,brickSpacing=10;
    int starX=(screenWidth-(5*brickWidth+4*brickSpacing))/2;
    for(int i=0; i<5; ++i)
    {
        float x=startX+i*(brickWidth+brickSpacing);
        float y=100;
        bricks.emplace_back(x,y,brickWidth,brickHeight,true);
    }

    while(!WindowShouldClose())
    {
        ball.Move(screenWidth, screenHeight);
        paddle.Move();

        BeginDrawing();
        ClearBackground(RAYWHITE);
        ball.Draw();
        paddle.Draw();
        for(auto& brick:bricks)
        {
            if(brick.IsActive())brick.Draw();
        }
        EndDrawing();
    }

    CloseWindow();
    return 0;
}