#include "Tool.h"
#include "raylib.h"

Tool::Tool(Vector2 pos, ToolType t) {
    position = pos;
    type = t;
    radius = 15.0f;
    speed = 2.0f;       // 下落速度（可以自己调）
    active = true;
}

void Tool::Update() {
    position.y += speed; // 一直往下掉
}

void Tool::Draw() {
    Color c;
    const char* letter = "";

    // 根据类型决定颜色和字母
    switch (type) {
        case ToolType::MULTI_BALL: c = BLUE; letter = "M"; break;   // M = Multi
        case ToolType::BOMB:       c = RED;  letter = "B"; break;   // B = Bomb
        case ToolType::RESET_SPEED:c = GREEN;letter = "S"; break;   // S = Speed
    }

    // 画实心圆
    DrawCircleV(position, radius, c);
    // 画白色描边，让道具更醒目
    DrawCircleLines(position.x, position.y, radius, WHITE);
    
    // 在圆中间画字母（字号20，白色）
    DrawText(letter, position.x - 5, position.y - 10, 20, WHITE);
}

bool Tool::IsOffScreen() const{
    // 如果掉到屏幕最下面很远，就标记为不存活
    return position.y > GetScreenHeight() + 50;
}
