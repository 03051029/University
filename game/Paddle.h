#pragma once
#include "raylib.h"

class Paddle
{
    private:
    Rectangle rect;
    float speed;

    public:
    Paddle(Vector2 pos, float width, float height);
    void Move();
    void Draw();
};