#pragma once
#include "raylib.h"
#include "Ball.h"

// 定义三种道具的类型
enum class ToolType {
    MULTI_BALL,   // 蓝色：多球
    BOMB,         // 红色：炸弹
    RESET_SPEED   // 绿色：重置速度
};

class Tool {
public:
    Vector2 position;
    float radius;
    float speed;
    ToolType type;
    bool active; // 标记道具是否存活

    // 构造函数
    Tool(Vector2 pos, ToolType t);

    void Update(); // 往下掉
    void Draw();   // 画自己
    bool IsOffScreen() const; // 掉出屏幕了吗？
};
