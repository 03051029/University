#include <iostream>
#include <string>

class GameObject {
public:
    int position_x, position_y;
    GameObject(int x = 0, int y = 0) : position_x(x), position_y(y) {
        std::cout << "构造 GameObject (position_x=" << position_x << ", position_y=" << position_y << ")\n";
    }
    ~GameObject() {
        std::cout << "析构 GameObject\n";
    }
};

class PhysicalObject : public GameObject {
public:
    int velocity_x, velocity_y;
    int radius;
    PhysicalObject(int x = 0, int y = 0, int vx = 0, int vy = 0, int radius = 0) 
        : GameObject(x, y), velocity_x(vx), velocity_y(vy), radius(radius) {
        std::cout << "构造 PhysicalObject (velocity_x=" << velocity_x << ", velocity_y=" << velocity_y << ", radius=" << radius << ")\n";
    }
    ~PhysicalObject() {
        std::cout << "析构 PhysicalObject\n";
    }
};

class VisualObject : public GameObject {
public:
    std::string color;
    bool visible;
    VisualObject(int x = 0, int y = 0, std::string color = "white", bool visible = true) 
        : GameObject(x, y), color(color), visible(visible) {
        std::cout << "构造 VisualObject (color=" << color << ", visible=" << visible << ")\n";
    }
    ~VisualObject() {
        std::cout << "析构 VisualObject\n";
    }
};

//Ball类同时继承PhysicalObject和VisualObject
class Ball : public PhysicalObject, public VisualObject {
public:
    int scoreValue;
    Ball(int x = 0, int y = 0, int vx = 0, int vy = 0, int radius = 0, 
         std::string color = "white", bool visible = true, int scoreValue = 10)
        : PhysicalObject(x, y, vx, vy, radius), 
          VisualObject(x, y, color, visible), 
          scoreValue(scoreValue) {
        std::cout << "构造 Ball (scoreValue=" << scoreValue << ")\n";
    }
    ~Ball() {
        std::cout << "析构 Ball\n";
    }
};

//Bricks类继承
class Bricks : public PhysicalObject, public VisualObject {
public:
    int durability;
    Bricks(int x = 0, int y = 0, int vx = 0, int vy = 0, int radius = 0, 
           std::string color = "red", bool visible = true, int durability = 1)
        : PhysicalObject(x, y, vx, vy, radius), 
          VisualObject(x, y, color, visible), 
          durability(durability) {
        std::cout << "构造 Bricks (durability=" << durability << ")\n";
    }
    ~Bricks() {
        std::cout << "析构 Bricks\n";
    }
};

//Paddle类继承
class Paddle : public PhysicalObject, public VisualObject {
public:
    int width;
    Paddle(int x = 0, int y = 0, int vx = 0, int vy = 0, int radius = 0, 
           std::string color = "blue", bool visible = true, int width = 50)
        : PhysicalObject(x, y, vx, vy, radius), 
          VisualObject(x, y, color, visible), 
          width(width) {
        std::cout << "构造 Paddle (width=" << width << ")\n";
    }
    ~Paddle() {
        std::cout << "析构 Paddle\n";
    }
};
