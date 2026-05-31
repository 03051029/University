#include <iostream>
#include <vector>

//抽象基类
class GameObject {
public:
    virtual void Update() = 0;
    virtual void Draw() = 0;
    virtual ~GameObject() {}
};

//派生类Ball
class Ball : public GameObject {
public:
    void Update() override {
        std::cout << "Ball: 更新位置和速度" << std::endl;
    }
    
    void Draw() override {
        std::cout << "Ball: 绘制球" << std::endl;
    }
};

//派生类Paddle
class Paddle : public GameObject {
public:
    void Update() override {
        std::cout << "Paddle: 更新板的位置" << std::endl;
    }
    
    void Draw() override {
        std::cout << "Paddle: 绘制板" << std::endl;
    }
};

//派生类Brick
class Brick : public GameObject {
public:
    void Update() override {
        std::cout << "Brick: 更新砖块状态" << std::endl;
    }

    void Draw() override {
        std::cout << "Brick: 绘制砖块" << std::endl;
    }
};

int main() {
    std::vector<GameObject*> gameObjects;
    
    gameObjects.push_back(new Ball());
    gameObjects.push_back(new Paddle());
    gameObjects.push_back(new Brick());
    
    std::cout << "=== 游戏对象更新 ===" << std::endl;
    for (GameObject* obj : gameObjects) {
        obj->Update();
    }
    
    std::cout << "\n=== 游戏对象绘制 ===" << std::endl;
    for (GameObject* obj : gameObjects) {
        obj->Draw();
    }
    
    for (GameObject* obj : gameObjects) {
        delete obj;
    }
    gameObjects.clear();
    
    return 0;
}
