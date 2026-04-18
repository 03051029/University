#pragma once
#include "raylib.h"

class Ball
{
    private:
    Vector2 position;
    Vector2 speed;
    float radius;

    public:
    Ball(Vector2 pos, Vector2 spd, float r);
    void Move(int screenWidth, int screenHeight);
    void Draw();
};

