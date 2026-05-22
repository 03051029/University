#ifndef BRICK_H
#define BRICK_H
#include "raylib.h"

class Brick {
private:
    Rectangle rect;
    Color color;

public:
    Brick(float x, float y, float width, float height, Color c);
    void Draw();    
    bool active;
    bool IsActive() { return active; }
    void SetActive(bool a) { active = a; }
    Rectangle GetRect() { return rect; }
    static bool isTextureLoaded;
};

#endif
