#include "raylib.h"

class Player
{
    public:
    float x,y;
    float width,height;

    float speed;

    Player();
    void Update();
    void Draw();
};