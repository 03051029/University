#ifndef BALL_H
#define BALL_H
#include "raylib.h"
#include <vector>

struct Particle{
    Vector2 position;
    float alpha;
    float radius;
    Color color;

    void Update(){
        alpha -= 0.04f;
        radius -= 0.15f;
    }

    bool IsDead()const{
        return alpha <= 0.0f;
    }

    void Draw()const{
        if(!IsDead()){
            DrawCircleV(position,radius,Fade(color,alpha));
        }
    }
};



class Ball {
private:
    Vector2 position;
    float radius;
    float gravity;
    float maxSpeed;
    float bounceForce;
    bool launched;
    float launchCooldown;

    std::vector<Particle>particles;
    
public:
    Ball(Vector2 pos, Vector2 sp, float r);
    void SetPosition(Vector2 pos) { position = pos; }

    Vector2 speed;
    void Move(float dt);
    void Draw();
    void ApplyGravity(float dt);
    void BounceEdge(int screenWidth, int screenHeight);
    void BouncePaddle(Rectangle paddleRect);
    bool CheckBrickCollision(Rectangle brickRect);
    
    void Launch(float paddleX, float paddleWidth);
    void ResetToPaddle(float paddleX, float paddleY);
    void Reset(Vector2 pos, Vector2 sp);
    void AddBounceForce(float force);
    
    Vector2 GetPosition() const{ return position; }
    float GetRadius() const{ return radius; }
    Vector2 GetSpeed() const{ return speed; }
    void SetSpeed(Vector2 sp) { speed = sp; }
    bool IsLaunched() const{ return launched; }
};

#endif
