#include "Brick.h"
#include "raylib.h"

bool Brick::isTextureLoaded = false;

Brick::Brick(float x, float y, float width, float height, Color c) {
    rect = { x, y, width, height };
    active = true;
    color = c;
}

void Brick::Draw() {
    if (!active) return;
    Color finalColor = isTextureLoaded ? GOLD : color;
    DrawRectangleRec(rect, finalColor);
}
