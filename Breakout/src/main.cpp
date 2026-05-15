#include "raylib.h"
#include "Ball.h"
#include "Paddle.h"
#include "Brick.h"
#include "Tool.h"
#include "Network.h"

#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <algorithm>
#include <cmath>
#include <iostream>
#include <thread>
#include <mutex>
#include <future>

struct ScoreEntry {
    char name[32];
    int score;
    time_t timestamp;
};

struct ExplosionParticle {
    Vector2 position;
    Vector2 velocity;
    Color color;
    float size;
    float alpha;
    float life;
};

std::vector<ExplosionParticle> particles; 

void SpawnExplosion(float x, float y, Color brickColor) {
    for (int i = 0; i < 25; i++) {
        ExplosionParticle p;
        p.position = { x, y };
        p.velocity = { (float)GetRandomValue(-500, 500) / 100.0f, (float)GetRandomValue(-300, 300) / 100.0f };
        p.color = brickColor;
        p.size = (float)GetRandomValue(5, 12);
        p.alpha = 1.0f;
        p.life = (float)GetRandomValue(40, 80) / 100.0f;
        particles.push_back(p);
    }
}

class Leaderboard {
private:
    static const int MAX_ENTRIES = 10;
    ScoreEntry entries[MAX_ENTRIES];
    int count;
    const char* filename;
public:
    Leaderboard(const char* file) : count(0), filename(file) { Load(); }
    void Load() {
        FILE* f = fopen(filename, "r");
        if (f) { count = 0; while (count < MAX_ENTRIES && fscanf(f, "%31s %d %ld", entries[count].name, &entries[count].score, &entries[count].timestamp) == 3) count++; fclose(f); }
    }
    void Save() {
        FILE* f = fopen(filename, "w");
        if (f) { for (int i = 0; i < count; i++) fprintf(f, "%s %d %ld\n", entries[i].name, entries[i].score, entries[i].timestamp); fclose(f); }
    }
    int AddScore(const char* name, int score) {
        if (count >= MAX_ENTRIES && score <= entries[count - 1].score) return 0;
        ScoreEntry newEntry; strncpy(newEntry.name, name, 31); newEntry.name[31] = '\0'; newEntry.score = score; newEntry.timestamp = time(nullptr);
        int pos = 0; while (pos < count && entries[pos].score >= score) pos++;
        if (count < MAX_ENTRIES) count++;
        for (int i = count - 1; i > pos; i--) entries[i] = entries[i - 1];
        entries[pos] = newEntry; Save(); return pos + 1;
    }
    bool GetEntry(int rank, ScoreEntry& entry) { if (rank > 0 && rank <= count) { entry = entries[rank - 1]; return true; } return false; }
    int GetCount() { return count; }
    bool CanEnter(int score) { return count < MAX_ENTRIES || score > entries[count - 1].score; }
};

static Font chineseFont;
void InitChineseFont(void) { chineseFont = GetFontDefault(); printf("Font init.\n"); }
void DrawChineseText(const char* text, int x, int y, int fontSize, Color color) { Vector2 pos = { (float)x, (float)y }; DrawTextEx(chineseFont, text, pos, (float)fontSize, 2, color); }
void DrawChineseTextCentered(const char* text, int y, int fontSize, Color color) { Vector2 size = MeasureTextEx(chineseFont, text, (float)fontSize, 2); DrawChineseText(text, (GetScreenWidth() - (int)size.x) / 2, y, fontSize, color); }
int CalculateScore(int baseScore, float gameTime) { float multiplier = 5.0f - gameTime * 0.05f; if (multiplier < 1.0f) multiplier = 1.0f; return (int)(baseScore * multiplier); }

std::mutex loadingMutex;
bool isLoading = false;
bool asyncLoadComplete = false;
std::future<void> loadFuture;

void SimulateHeavyLoading() {
    std::this_thread::sleep_for(std::chrono::seconds(3)); // 模拟3秒加载
    std::lock_guard<std::mutex> lock(loadingMutex);
    isLoading = false;
    asyncLoadComplete = true;
}

int main() {
    const int screenWidth = 800, screenHeight = 600;
    InitWindow(screenWidth, screenHeight, "Breakout - Enhanced Edition");
    InitChineseFont();
    Leaderboard leaderboard("scores.txt");
//======================================================================================
    NetworkManager net;
    int gameMode = 0; // 0=未选择, 1=单机, 2=主机, 3=客户端
    
    // --- 网络同步用的变量 (统一用这套) ---
    GameState netState = {0};
    Vector2 prevBallPos = {0, 0};
    Vector2 targetBallPos = {0, 0};
    float lerpTimer = 0.0f;
    
    // 对手挡板矩形 (宽度120，高度15，Y坐标等选完模式再定)
    Rectangle opponentPaddleRect = { 0.0f, 0.0f, 120.0f, 15.0f }; 
//======================================================================================
    // --- 游戏初始化 ---
    std::vector<Ball> balls;
    balls.push_back(Ball({400.0f, 530.0f}, {0.0f, 0.0f}, 10.0f));
    
    Paddle paddle(340.0f, 550.0f, 120.0f, 15.0f);
    std::vector<Tool> tools; 
    bool hasBomb = false;
    std::vector<Brick> bricks;
    Color brickColors[] = {RED, ORANGE, YELLOW, GREEN, BLUE};

    int score = 0, lives = 3, winCount = (int)bricks.size(), playerRank = 0;
    bool gameOver = false, paused = false, victory = false, showLeaderboard = false;
    float gameTime = 0.0f;

    auto ResetGame = [&]() {
        balls.clear(); balls.push_back(Ball({400.0f, 530.0f}, {0.0f, 0.0f}, 10.0f));
        tools.clear(); hasBomb = false; particles.clear();
        score = 0; lives = 3; gameOver = false; victory = false; paused = false; showLeaderboard = false; gameTime = 0.0f; playerRank = 0;
        bricks.clear();
        for (int row = 0; row < 5; row++) for (int col = 0; col < 8; col++) bricks.emplace_back(50 + col * 95, 80 + row * 35, 85, 25, brickColors[row]);
        winCount = (int)bricks.size();
    };
    ResetGame();

    // --- 启动菜单 ---
    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(BLACK);
        DrawText("1. Single Player", 300, 250, 30, WHITE);
        DrawText("2. Host Game (Co-op)", 300, 300, 30, BLUE);
        DrawText("3. Join Game (Co-op)", 300, 350, 30, GREEN);
        EndDrawing();

        if (IsKeyPressed(KEY_ONE)) {
            gameMode = 1; // 单机
            break;        // 加上 break！跳出菜单循环，进入游戏
        }
        if (IsKeyPressed(KEY_TWO)) {
            gameMode = 2; // 联机-主机
            net.Init(true); 
            opponentPaddleRect.y = 550.0f;  // 设定队友(客户端)的挡板在底部
            break;
        }
        if (IsKeyPressed(KEY_THREE)) {
            gameMode = 3; // 联机-客户端
            char ip[32];
            printf("请输入主机的 IP 地址: ");
            scanf("%31s", ip);
            net.Init(false, ip);
            opponentPaddleRect.y = 550.0f; // 设定队友(主机)的挡板在底部
            break;
        }
    }

    SetTargetFPS(60);
    
    while (!WindowShouldClose()) {
        if (IsKeyPressed(KEY_P) && !gameOver) paused = !paused;
        if (IsKeyPressed(KEY_R)) ResetGame();
        if (IsKeyPressed(KEY_L)) showLeaderboard = !showLeaderboard;
        if (IsKeyPressed(KEY_T)) {
            std::lock_guard<std::mutex> lock(loadingMutex);
            if (!isLoading) {
                isLoading = true;
                asyncLoadComplete = false;
                loadFuture = std::async(std::launch::async, SimulateHeavyLoading);
            }
        }

        bool checkComplete = false;
        {
            std::lock_guard<std::mutex> lock(loadingMutex);
            checkComplete = asyncLoadComplete;
        }
        if (checkComplete) {
            Brick::isTextureLoaded = true; // 通知砖块变色
        }
        
        if (!gameOver && !paused) {
            // ==========================================
            // 分支 1：单机模式 或 主机模式
            // ==========================================
            if (gameMode == 1 || gameMode == 2) { // 只有单机(1)和主机(2)才跑物理碰撞

                
                // --- 原版的 粒子、道具、炸弹逻辑 完全保留 ---
                for (auto& p : particles) { p.position.x += p.velocity.x; p.position.y += p.velocity.y; p.velocity.y += 0.15f; p.life -= GetFrameTime(); p.alpha = (p.life > 0.0f) ? (p.life / 0.8f) : 0.0f; if (p.alpha > 1.0f) p.alpha = 1.0f; p.size *= 0.97f; }
                particles.erase(std::remove_if(particles.begin(), particles.end(), [](const ExplosionParticle& p) { return p.alpha <= 0.0f; }), particles.end());
                for (auto& tool : tools) tool.Update();
                tools.erase(std::remove_if(tools.begin(), tools.end(), [](const Tool& t) { return t.IsOffScreen(); }), tools.end());

                if (IsKeyPressed(KEY_B) && hasBomb && !balls.empty()) {
                    hasBomb = false; int closestIndex = -1; float minDist = 99999.0f; Vector2 bombPos = balls[0].GetPosition();
                    for (int i = 0; i < bricks.size(); i++) { if (!bricks[i].IsActive()) continue; float dx = bombPos.x - (bricks[i].GetRect().x + bricks[i].GetRect().width/2); float dy = bombPos.y - (bricks[i].GetRect().y + bricks[i].GetRect().height/2); float dist = sqrt(dx*dx + dy*dy); if (dist < minDist) { minDist = dist; closestIndex = i; } }
                    if (closestIndex != -1) { float explosionRadius = 120.0f; Vector2 center = {bricks[closestIndex].GetRect().x + bricks[closestIndex].GetRect().width/2, bricks[closestIndex].GetRect().y + bricks[closestIndex].GetRect().height/2}; for (auto& brick : bricks) { float dx = center.x - (brick.GetRect().x + brick.GetRect().width/2); float dy = center.y - (brick.GetRect().y + brick.GetRect().height/2); if (sqrt(dx*dx + dy*dy) < explosionRadius) { if(brick.IsActive()) { brick.SetActive(false); score += CalculateScore(10, gameTime); winCount--; } } } }
                }

                for (auto& tool : tools) { if (CheckCollisionCircleRec(tool.position, tool.radius, paddle.GetRect())) { tool.active = false; switch (tool.type) { case ToolType::MULTI_BALL: if (!balls.empty()) { Ball newBall1 = balls[0]; newBall1.speed.x *= -1; Ball newBall2 = balls[0]; newBall2.speed.x *= 1.5f; balls.push_back(newBall1); balls.push_back(newBall2); } break; case ToolType::BOMB: hasBomb = true; break; case ToolType::RESET_SPEED: for (auto& b : balls) { float len = sqrt(b.speed.x * b.speed.x + b.speed.y * b.speed.y); if (len > 0) { b.speed.x = (b.speed.x / len) * 6.0f; b.speed.y = (b.speed.y / len) * 6.0f; } } break; } } }
                tools.erase(std::remove_if(tools.begin(), tools.end(), [](const Tool& t) { return !t.active; }), tools.end());

                // --- 原版的 挡板、发射、物理碰撞 完全保留 ---
                if (balls.empty()) gameTime += GetFrameTime(); else if (balls[0].IsLaunched()) gameTime += GetFrameTime();
                float currentSpeed = (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) ? 28.0f : 18.0f;
                if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) paddle.MoveLeft(currentSpeed);
                if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) paddle.MoveRight(currentSpeed);
                
                if (!balls.empty() && !balls[0].IsLaunched()) { balls[0].ResetToPaddle(paddle.GetRect().x + paddle.GetRect().width / 2, paddle.GetRect().y); if (IsKeyPressed(KEY_SPACE)) balls[0].Launch(paddle.GetRect().x + paddle.GetRect().width / 2, paddle.GetRect().width); }

                for (auto& b : balls) {
                    if (!b.IsLaunched()) continue;
                    b.ApplyGravity(); b.Move(); b.BounceEdge(screenWidth, screenHeight); b.BouncePaddle(paddle.GetRect());
                    for (auto& brick : bricks) {
                        if (brick.IsActive() && b.CheckBrickCollision(brick.GetRect())) {
                            brick.SetActive(false); score += CalculateScore(10, gameTime); winCount--;
                            float bx = brick.GetRect().x + brick.GetRect().width / 2; float by = brick.GetRect().y + brick.GetRect().height / 2;
                            SpawnExplosion(bx, by, (Color){GetRandomValue(150,255), GetRandomValue(150,255), GetRandomValue(150,255), 255 });
                            if (GetRandomValue(1, 100) <= 50) { int randomType = GetRandomValue(0, 2); ToolType t = static_cast<ToolType>(randomType); float tx = brick.GetRect().x + brick.GetRect().width / 2; float ty = brick.GetRect().y + brick.GetRect().height / 2; tools.push_back(Tool({tx, ty}, t)); }
                            break; 
                        }
                    }
                }

                balls.erase(std::remove_if(balls.begin(), balls.end(), [](const Ball& b) { return b.GetPosition().y > screenHeight + 50; }), balls.end());
                if (balls.empty()) { lives--; score -= 50; if (score < 0) score = 0; if (lives <= 0) { gameOver = true; victory = false; if (leaderboard.CanEnter(score)) playerRank = leaderboard.AddScore("Player", score); } else balls.push_back(Ball({400.0f, 530.0f}, {0.0f, 0.0f}, 10.0f)); }
                if (winCount <= 0) { gameOver = true; victory = true; if (leaderboard.CanEnter(score)) playerRank = leaderboard.AddScore("Player", score); }


                // --- 主机专属网络逻辑：接收客户端，发送状态 ---
                 if (gameMode == 2) { // 如果是主机，才发包
                    float clientX = 0;
                    if (net.ReceiveInput(clientX)) {
                        opponentPaddleRect.x = clientX; // 拿到队友的挡板位置
                    }

                    netState.ballX = balls[0].GetPosition().x;
                    netState.ballY = balls[0].GetPosition().y;
                    netState.hostPaddleX = paddle.GetRect().x;
                    netState.clientPaddleX = opponentPaddleRect.x;
                    netState.score = score; netState.lives = lives;
                    netState.gameOver = gameOver; netState.victory = victory;
                    for(int i=0; i<40; i++) netState.brickActive[i] = bricks[i].IsActive() ? 1 : 0;
                    net.SendState(netState);
                }

            } 
            // ==========================================
            // 分支 2：客户端模式 (只负责发挡板、收状态、画画)
            // ==========================================
            else {
                // 1. 客户端自己移动挡板
                float currentSpeed = (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) ? 28.0f : 18.0f;
                if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) paddle.MoveLeft(currentSpeed);
                if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) paddle.MoveRight(currentSpeed);

                // 2. 把自己的位置发给主机
                net.SendInput(paddle.GetRect().x);

                                // 3. 接收主机的世界状态
                GameState receivedState;
                if (net.ReceiveState(receivedState)) {
                    score = receivedState.score; lives = receivedState.lives;
                    gameOver = receivedState.gameOver; victory = receivedState.victory;
                    for(int i=0; i<40; i++) bricks[i].SetActive(receivedState.brickActive[i] == 1);
                    opponentPaddleRect.x = receivedState.hostPaddleX;
                    
                    // 自己手写插值，不再依赖外部函数
                    prevBallPos = targetBallPos;
                    targetBallPos = {receivedState.ballX, receivedState.ballY};
                    lerpTimer = 0.0f;
                }

                // 用插值后的位置强行覆盖客户端的球
                if (!balls.empty()) {
                    lerpTimer += GetFrameTime();
                    float factor = lerpTimer / 0.016f; 
                    if (factor > 1.0f) factor = 1.0f;
                    
                    Vector2 finalPos = {
                        prevBallPos.x + (targetBallPos.x - prevBallPos.x) * factor,
                        prevBallPos.y + (targetBallPos.y - prevBallPos.y) * factor
                    };
                    balls[0].SetPosition(finalPos);
                }

            }
        }

        // ==========================================
        // 绘制逻辑 (完全不需要动)
        // ==========================================
        BeginDrawing();
        ClearBackground(Color{30, 30, 40, 255});
        DrawRectangle(0, 0, 5, screenHeight, GRAY); DrawRectangle(screenWidth - 5, 0, 5, screenHeight, GRAY); DrawRectangle(0, 0, screenWidth, 5, GRAY);
        for (auto& brick : bricks) brick.Draw();
        for (auto& p : particles) DrawRectangleV(p.position, { p.size, p.size }, Fade(p.color, p.alpha));

        // 【新增】如果是联机模式，画一下对手的挡板（用蓝色区分）
        if (gameMode == 2 || gameMode == 3) DrawRectangleRec(opponentPaddleRect, Fade(BLUE, 0.7f));

        paddle.Draw(); 
        for (auto& b : balls) b.Draw();
        for (auto& tool : tools) tool.Draw();
        if (hasBomb) DrawText("[ BOMB READY! Press B ]", screenWidth/2 - 100, screenHeight - 30, 20, RED);
        
        DrawChineseText("Score:", 20, 8, 24, WHITE); DrawText(TextFormat("%d", score), 80, 10, 24, YELLOW);
        DrawChineseText("Lives:", 650, 8, 24, WHITE); DrawText(TextFormat("%d", lives), 710, 10, 24, lives > 1 ? GREEN : RED);
        DrawChineseText("Time:", 20, 35, 20, Fade(WHITE, 0.8f)); DrawText(TextFormat("%.1fSecond", gameTime), 75, 37, 20, Fade(WHITE, 0.8f));
        float currentMultiplier = 5.0f - gameTime * 0.05f; if (currentMultiplier < 1.0f) currentMultiplier = 1.0f;
        DrawText(TextFormat("x%.1f", currentMultiplier), 140, 37, 20, currentMultiplier > 2.0f ? GREEN : Fade(WHITE, 0.5f));
        
        if (!balls.empty() && !balls[0].IsLaunched() && (gameMode == 1 || gameMode == 2)) {
            Color flashColor = Fade(YELLOW, (sinf(GetTime() * 5.0f) + 1.0f) / 2.0f); // 产生 0~1 的呼吸灯效果
            DrawChineseTextCentered("Press SPACE", 55, 20, flashColor);
        }
        
        if (gameMode == 2) {
            DrawText("[HOST]", 10, screenHeight - 30, 20, GOLD);
        } else if (gameMode == 3) {
            DrawText("[CLIENT]", 10, screenHeight - 30, 20, GREEN);
        } else {
            DrawChineseText("P-Paused R-Restart L-Rank", 280, 12, 18, Fade(WHITE, 0.6f));
        }

        if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) DrawText(">>> BOOST <<<", 350, 575, 18, YELLOW);
        
        if (paused && !gameOver) { DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.7f)); DrawChineseTextCentered("Pause", screenHeight/2 - 40, 48, YELLOW); DrawChineseTextCentered("Press P to continue", screenHeight/2 + 30, 24, WHITE); }
        
        if (gameOver) {
            DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.85f));
            if (victory) { DrawChineseTextCentered("You Win!", screenHeight/2 - 80, 48, GREEN); DrawText(TextFormat("FINAL SCORE: %d", score), screenWidth/2 - 100, screenHeight/2 - 30, 28, YELLOW); }
            else { DrawChineseTextCentered("Game Over", screenHeight/2 - 80, 48, RED); DrawText(TextFormat("SCORE: %d", score), screenWidth/2 - 60, screenHeight/2 - 30, 28, YELLOW); }
            if (playerRank > 0) { char rankText[64]; sprintf(rankText, "Congratulations! You reached Rank %d!", playerRank); DrawChineseTextCentered(rankText, screenHeight/2 + 40, 24, GOLD); }
            DrawChineseTextCentered("Press R to restart", screenHeight/2 + 90, 24, WHITE);
        }
        
        if (showLeaderboard) {
            DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.9f)); DrawChineseTextCentered("RANK", 40, 36, GOLD);
            DrawText("RANK", 150, 90, 20, Fade(WHITE, 0.6f)); DrawText("NAME", 250, 90, 20, Fade(WHITE, 0.6f)); DrawText("SCORE", 450, 90, 20, Fade(WHITE, 0.6f)); DrawText("DATE", 550, 90, 20, Fade(WHITE, 0.6f));
            DrawLine(150, 115, 700, 115, Fade(WHITE, 0.3f));
            for (int i = 0; i < leaderboard.GetCount() && i < 10; i++) {
                ScoreEntry entry; if (leaderboard.GetEntry(i + 1, entry)) {
                    int y = 130 + i * 35; Color rowColor = (i == 0) ? GOLD : (i == 1) ? Color{192,192,192,255} : (i == 2) ? Color{205,127,50,255} : WHITE;
                    DrawText(TextFormat("#%d", i + 1), 150, y, 22, rowColor); DrawText(entry.name, 250, y, 22, rowColor); DrawText(TextFormat("%d", entry.score), 450, y, 22, rowColor);
                    char dateStr[32]; strftime(dateStr, sizeof(dateStr), "%m/%d", localtime(&entry.timestamp)); DrawText(dateStr, 550, y, 20, Fade(rowColor, 0.7f));
                }
            }
            if (leaderboard.GetCount() == 0) DrawChineseTextCentered("No Records", screenHeight/2, 24, Fade(WHITE, 0.5f));
            DrawChineseTextCentered("Press L to close leaderboard", screenHeight - 50, 20, Fade(WHITE, 0.5f));
        }

        bool drawLoading = false;
        {
            std::lock_guard<std::mutex> lock(loadingMutex);
            drawLoading = isLoading;
        }
        if (drawLoading) {
            DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.8f));
            DrawText("Loading...", screenWidth/2 - MeasureText("Loading...", 40)/2, screenHeight/2 - 20, 40, YELLOW);
        }

        EndDrawing();
    }
    
    net.Close();
    CloseWindow();
    return 0;
}
