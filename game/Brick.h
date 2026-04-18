#pragma once
#include "raylib.h"

class Brick
{
    private:
    Rectangle rect;
    bool active;

    public:
    Brick(float x, float y, float width, float height, bool isActive);
    bool IsActive()const;
    void Draw();
};