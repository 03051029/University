#include "raylib.h"
#include "Ball.h"
#include "Paddle.h"
#include "Brick.h"
#include "Tool.h"
#include <vector>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <ctime>
#include <algorithm>
#include <cmath>

#include <sys/socket.h>
#include <netinet/in.h>
#include <arpa/inet.h>
#include <unistd.h>
#include <fcntl.h>    // 新增！防止画面卡死

// 游戏联机状态
enum NetworkState { PLAYING, WAITING, RESULT };

struct ScorePacket {
    int finalScore;
    int magic;
};


struct ScoreEntry {
    char name[32];
    int score;
    time_t timestamp;
};

// --- 砖块破碎特效定义 (专门的名字，不和Ball里的冲突) ---
struct ExplosionParticle {
    Vector2 position;
    Vector2 velocity;
    Color color;
    float size;
    float alpha;
    float life;
};

// 专门装爆炸碎片的数组
std::vector<ExplosionParticle> particles; 

// 生成爆炸碎片的函数
void SpawnExplosion(float x, float y, Color brickColor) {
    for (int i = 0; i < 25; i++) {
        ExplosionParticle p; // 注意这里也改成了 ExplosionParticle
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
        if (f) {
            count = 0;
            while (count < MAX_ENTRIES && fscanf(f, "%31s %d %ld", entries[count].name, &entries[count].score, &entries[count].timestamp) == 3) {
                count++;
            }
            fclose(f);
        }
    }
    
    void Save() {
        FILE* f = fopen(filename, "w");
        if (f) {
            for (int i = 0; i < count; i++) fprintf(f, "%s %d %ld\n", entries[i].name, entries[i].score, entries[i].timestamp);
            fclose(f);
        }
    }
    
    int AddScore(const char* name, int score) {
        if (count >= MAX_ENTRIES && score <= entries[count - 1].score) return 0;
        ScoreEntry newEntry;
        strncpy(newEntry.name, name, 31); newEntry.name[31] = '\0';
        newEntry.score = score; newEntry.timestamp = time(nullptr);
        int pos = 0;
        while (pos < count && entries[pos].score >= score) pos++;
        if (count < MAX_ENTRIES) count++;
        for (int i = count - 1; i > pos; i--) entries[i] = entries[i - 1];
        entries[pos] = newEntry;
        Save();
        return pos + 1;
    }
    
    bool GetEntry(int rank, ScoreEntry& entry) { if (rank > 0 && rank <= count) { entry = entries[rank - 1]; return true; } return false; }
    int GetCount() { return count; }
    bool CanEnter(int score) { return count < MAX_ENTRIES || score > entries[count - 1].score; }
};

static Font chineseFont;
static bool fontLoaded = false;

void InitChineseFont(void) {
    chineseFont = GetFontDefault();
    fontLoaded = true;
    printf("使用默认英文字体。\n");
}

void DrawChineseText(const char* text, int x, int y, int fontSize, Color color) { Vector2 pos = { (float)x, (float)y }; DrawTextEx(chineseFont, text, pos, (float)fontSize, 2, color); }
void DrawChineseTextCentered(const char* text, int y, int fontSize, Color color) { Vector2 size = MeasureTextEx(chineseFont, text, (float)fontSize, 2); DrawChineseText(text, (GetScreenWidth() - (int)size.x) / 2, y, fontSize, color); }

int CalculateScore(int baseScore, float gameTime) {
    float multiplier = 5.0f - gameTime * 0.05f;
    if (multiplier < 1.0f) multiplier = 1.0f;
    return (int)(baseScore * multiplier);
}

int main() {    
    const int screenWidth = 800, screenHeight = 600;
    InitWindow(screenWidth, screenHeight, "Breakout - Enhanced Edition");
    InitChineseFont();
    Leaderboard leaderboard("scores.txt");

        // ==================== 新增：联机模式选择菜单 ====================
    int mode = 0; // 0=未选, 1=主机, 2=客户端
    while (!WindowShouldClose() && mode == 0) {
        BeginDrawing();
        ClearBackground(BLACK);
        DrawText("Select Mode:", 350, 200, 40, YELLOW);
        DrawText("1. Host (Create Game)", 300, 280, 30, WHITE);
        DrawText("2. Client (Join Game)", 300, 330, 30, WHITE);
        EndDrawing();
        
        if (IsKeyPressed(KEY_ONE)) mode = 1;
        if (IsKeyPressed(KEY_TWO)) mode = 2;
    }
    
    bool isHost = (mode == 1);

    // 统一的网络变量
    int sock;
    struct sockaddr_in targetAddr; // 无论是主机还是客户端，发数据都发给这个地址
    struct sockaddr_in tempAddr;   // 用来暂存收到的数据来源
    socklen_t addrLen = sizeof(tempAddr);

    if (isHost) {
        // ====== 原来的主机逻辑 ======
        sock = socket(AF_INET, SOCK_DGRAM, 0);
        struct sockaddr_in serverAddr;
        serverAddr.sin_family = AF_INET;
        serverAddr.sin_port = htons(12345);         // 主机守在 12345
        serverAddr.sin_addr.s_addr = INADDR_ANY;
        bind(sock, (struct sockaddr*)&serverAddr, sizeof(serverAddr));

        targetAddr.sin_family = AF_INET;
        targetAddr.sin_port = htons(12346);         // 目标是客户端的 12346
        inet_pton(AF_INET, "127.0.0.1", &targetAddr.sin_addr); 
    } else {
        // ====== 新增的客户端逻辑 ======
        sock = socket(AF_INET, SOCK_DGRAM, 0);
        struct sockaddr_in myAddr;
        myAddr.sin_family = AF_INET;
        myAddr.sin_port = htons(12346);             // 客户端守在 12346
        myAddr.sin_addr.s_addr = INADDR_ANY;
        bind(sock, (struct sockaddr*)&myAddr, sizeof(myAddr));

        targetAddr.sin_family = AF_INET;
        targetAddr.sin_port = htons(12345);         // 目标是主机的 12345
        inet_pton(AF_INET, "127.0.0.1", &targetAddr.sin_addr); 
    }

    // 统一设置为非阻塞（主机客户端都必须加！）
    fcntl(sock, F_SETFL, O_NONBLOCK);
    // ===============================================================


    std::vector<Ball> balls; // 【修改】改成球的数组，为了支持多球
    balls.push_back(Ball({400.0f, 530.0f}, {0.0f, 0.0f}, 10.0f)); // 初始放入一颗球
    
    Paddle paddle(340.0f, 550.0f, 120.0f, 15.0f);
    
    std::vector<Tool> tools; // 【新增】道具列表
    bool hasBomb = false;    // 【新增】是否拥有炸弹

    std::vector<Brick> bricks;
    Color brickColors[] = {RED, ORANGE, YELLOW, GREEN, BLUE};
    for (int row = 0; row < 5; row++) {
        for (int col = 0; col < 8; col++) {
            bricks.emplace_back(50 + col * 95, 80 + row * 35, 85, 25, brickColors[row]);
        }
    }
    
    int score = 0, lives = 3, winCount = (int)bricks.size(), playerRank = 0;
    bool gameOver = false, paused = false, victory = false, showLeaderboard = false;

    float gameTime = 0.0f;
    
// ====== 网络：在循环外定义好接收缓存和状态 ======
    NetworkState state = PLAYING;
    int enemyScore = 0;
    const char* resultText = "";
    ScorePacket recvPacket;
    // =================================================

        SetTargetFPS(60);
    while (!WindowShouldClose()) {
        // ================= 1. 按键输入（永远运行） =================
        if (IsKeyPressed(KEY_P) && !gameOver) paused = !paused;
        if (IsKeyPressed(KEY_R)) {
            balls.clear(); 
            balls.push_back(Ball({400.0f, 530.0f}, {0.0f, 0.0f}, 10.0f)); 
            tools.clear(); hasBomb = false; 
            
            score = 0; lives = 3; gameOver = false; victory = false; paused = false; showLeaderboard = false; gameTime = 0.0f;
            bricks.clear();
            for (int row = 0; row < 5; row++) for (int col = 0; col < 8; col++) bricks.emplace_back(50 + col * 95, 80 + row * 35, 85, 25, brickColors[row]);
            winCount = (int)bricks.size();
            state = PLAYING;
        }
        if (IsKeyPressed(KEY_L)) showLeaderboard = !showLeaderboard;
        
        // ================= 2. 游戏逻辑（只在游戏进行时运行） =================
        if (!gameOver && !paused) {
            // --- 0. 更新粒子特效 ---
            for (auto& p : particles) {
                p.position.x += p.velocity.x;
                p.position.y += p.velocity.y;
                p.velocity.y += 0.15f;
                p.life -= GetFrameTime();
                p.alpha = (p.life > 0.0f) ? (p.life / 0.8f) : 0.0f; 
                if (p.alpha > 1.0f) p.alpha = 1.0f;
                p.size *= 0.97f;
            }
            particles.erase(std::remove_if(particles.begin(), particles.end(), [](const ExplosionParticle& p) { return p.alpha <= 0.0f; }), particles.end());

            // --- 1. 更新道具 ---
            for (auto& tool : tools) tool.Update();
            tools.erase(std::remove_if(tools.begin(), tools.end(), [](const Tool& t) { return t.IsOffScreen(); }), tools.end());

            // --- 2. 炸弹逻辑 ---
            if (IsKeyPressed(KEY_B) && hasBomb && !balls.empty()) {
                hasBomb = false;
                int closestIndex = -1;
                float minDist = 99999.0f;
                Vector2 bombPos = balls[0].GetPosition();
                for (int i = 0; i < bricks.size(); i++) {
                    if (!bricks[i].IsActive()) continue;
                    float dx = bombPos.x - (bricks[i].GetRect().x + bricks[i].GetRect().width/2);
                    float dy = bombPos.y - (bricks[i].GetRect().y + bricks[i].GetRect().height/2);
                    float dist = sqrt(dx*dx + dy*dy);
                    if (dist < minDist) { minDist = dist; closestIndex = i; }
                }
                if (closestIndex != -1) {
                    float explosionRadius = 120.0f;
                    Vector2 center = {bricks[closestIndex].GetRect().x + bricks[closestIndex].GetRect().width/2, 
                                      bricks[closestIndex].GetRect().y + bricks[closestIndex].GetRect().height/2};
                    for (auto& brick : bricks) {
                        float dx = center.x - (brick.GetRect().x + brick.GetRect().width/2);
                        float dy = center.y - (brick.GetRect().y + brick.GetRect().height/2);
                        if (sqrt(dx*dx + dy*dy) < explosionRadius) {
                            if(brick.IsActive()) { brick.SetActive(false); score += CalculateScore(10, gameTime); winCount--; }
                        }
                    }
                }
            }

            // --- 3. 道具与板子碰撞 ---
            for (auto& tool : tools) {
                if (CheckCollisionCircleRec(tool.position, tool.radius, paddle.GetRect())) {
                    tool.active = false;
                    switch (tool.type) {
                        case ToolType::MULTI_BALL: 
                            if (!balls.empty()) {
                                Ball newBall1 = balls[0]; newBall1.speed.x *= -1;
                                Ball newBall2 = balls[0]; newBall2.speed.x *= 1.5f;
                                balls.push_back(newBall1); balls.push_back(newBall2);
                            }
                            break;
                        case ToolType::BOMB: hasBomb = true; break;
                        case ToolType::RESET_SPEED: 
                            for (auto& b : balls) {
                                float len = sqrt(b.speed.x * b.speed.x + b.speed.y * b.speed.y);
                                if (len > 0) { b.speed.x = (b.speed.x / len) * 6.0f; b.speed.y = (b.speed.y / len) * 6.0f; }
                            }
                            break;
                    }
                }
            }
            tools.erase(std::remove_if(tools.begin(), tools.end(), [](const Tool& t) { return !t.active; }), tools.end());

            // --- 4. 板子移动 ---
            if (balls.empty()) gameTime += GetFrameTime(); 
            else if (balls[0].IsLaunched()) gameTime += GetFrameTime();
            
            float currentSpeed = (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) ? 28.0f : 18.0f;
            if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) paddle.MoveLeft(currentSpeed);
            if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) paddle.MoveRight(currentSpeed);
            
            // --- 5. 发射逻辑 ---
            if (!balls.empty() && !balls[0].IsLaunched()) {
                balls[0].ResetToPaddle(paddle.GetRect().x + paddle.GetRect().width / 2, paddle.GetRect().y);
                if (IsKeyPressed(KEY_SPACE)) balls[0].Launch(paddle.GetRect().x + paddle.GetRect().width / 2, paddle.GetRect().width);
            }

            // --- 6. 球碰撞 ---
            for (auto& b : balls) {
                if (!b.IsLaunched()) continue;
                b.ApplyGravity(); b.Move(); b.BounceEdge(screenWidth, screenHeight); b.BouncePaddle(paddle.GetRect());
                for (auto& brick : bricks) {
                    if (brick.IsActive() && b.CheckBrickCollision(brick.GetRect())) {
                        brick.SetActive(false); score += CalculateScore(10, gameTime); winCount--;
                        float bx = brick.GetRect().x + brick.GetRect().width / 2;
                        float by = brick.GetRect().y + brick.GetRect().height / 2;
                        SpawnExplosion(bx, by, (Color){ (unsigned char)GetRandomValue(150,255), (unsigned char)GetRandomValue(150,255), (unsigned char)GetRandomValue(150,255), 255 });
                        if (GetRandomValue(1, 100) <= 50) {
                            int randomType = GetRandomValue(0, 2);
                            ToolType t = static_cast<ToolType>(randomType);
                            float tx = brick.GetRect().x + brick.GetRect().width / 2;
                            float ty = brick.GetRect().y + brick.GetRect().height / 2;
                            tools.push_back(Tool({tx, ty}, t));
                        }
                        break; 
                    }
                }
            }

            // --- 7. 掉球判定 ---
            balls.erase(std::remove_if(balls.begin(), balls.end(), [](const Ball& b) { return b.GetPosition().y > screenHeight + 50; }), balls.end());
            if (balls.empty()) { 
                lives--; score -= 50; if (score < 0) score = 0;
                if (lives <= 0) { 
                    gameOver = true; victory = false; 
                    state = WAITING;
                    ScorePacket pkt; pkt.magic = 8899; pkt.finalScore = score;
                    sendto(sock, &pkt, sizeof(pkt), 0, (struct sockaddr*)&targetAddr, sizeof(targetAddr));
                }
                else balls.push_back(Ball({400.0f, 530.0f}, {0.0f, 0.0f}, 10.0f)); 
            }

            // --- 8. 胜利判定（补上这个！！） ---
            if (winCount <= 0) {
                gameOver = true; victory = true;
                state = WAITING;
                ScorePacket pkt; pkt.magic = 8899; pkt.finalScore = score;
                sendto(sock, &pkt, sizeof(pkt), 0, (struct sockaddr*)&targetAddr, sizeof(targetAddr));
            }
        } // 🚨🚨🚨 游戏逻辑的大括号在这里完美关闭！ 🚨🚨🚨

        // ================= 3. 网络接收（永远监听，不受 gameOver 影响） =================
        if (state == WAITING) {
            ScorePacket pkt; pkt.magic = 8899; pkt.finalScore = score;
            sendto(sock, &pkt, sizeof(pkt), 0, (struct sockaddr*)&targetAddr, sizeof(targetAddr));

            int recvSize = recvfrom(sock, &recvPacket, sizeof(recvPacket), 0, (struct sockaddr*)&tempAddr, &addrLen);
            if (recvSize > 0) printf("抓到包啦！大小:%d, 暗号:%d\n", recvSize, recvPacket.magic);
            if (recvSize == sizeof(ScorePacket) && recvPacket.magic == 8899){
                enemyScore = recvPacket.finalScore;
                state = RESULT;
                if (score > enemyScore) resultText = "YOU WIN!";
                else if (score < enemyScore) resultText = "YOU LOSE!";
                else resultText = "DRAW!";
            }
        }

        // ================= 4. 画面绘制（永远绘制，不受 gameOver 影响） =================
        BeginDrawing();
        ClearBackground(Color{30, 30, 40, 255});
        DrawRectangle(0, 0, 5, screenHeight, GRAY); DrawRectangle(screenWidth - 5, 0, 5, screenHeight, GRAY); DrawRectangle(0, 0, screenWidth, 5, GRAY);
        
        for (auto& brick : bricks) brick.Draw();
        for (auto& p : particles) { DrawRectangleV(p.position, { p.size, p.size }, Fade(p.color, p.alpha)); }
        paddle.Draw(); 
        for (auto& b : balls) b.Draw();
        for (auto& tool : tools) tool.Draw();
        if (hasBomb) DrawText("[ BOMB READY! Press B ]", screenWidth/2 - 100, screenHeight - 30, 20, RED);
        
        DrawChineseText("Score:", 20, 8, 24, WHITE); DrawText(TextFormat("%d", score), 80, 10, 24, YELLOW);
        DrawChineseText("Lives:", 650, 8, 24, WHITE); DrawText(TextFormat("%d", lives), 710, 10, 24, lives > 1 ? GREEN : RED);
        DrawChineseText("Time:", 20, 35, 20, Fade(WHITE, 0.8f)); DrawText(TextFormat("%.1fSecond", gameTime), 75, 37, 20, Fade(WHITE, 0.8f));
        float currentMultiplier = 5.0f - gameTime * 0.05f; if (currentMultiplier < 1.0f) currentMultiplier = 1.0f;
        DrawText(TextFormat("x%.1f", currentMultiplier), 140, 37, 20, currentMultiplier > 2.0f ? GREEN : Fade(WHITE, 0.5f));
        if (!balls.empty() && !balls[0].IsLaunched()) DrawChineseTextCentered("Press SPACE", 55, 20, YELLOW);
        DrawChineseText("P-Paused R-Restart L-Rank", 280, 12, 18, Fade(WHITE, 0.6f));
        if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) DrawText(">>> BOOST <<<", 350, 575, 18, YELLOW);
        
        if (paused && !gameOver) {
            DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.7f));
            DrawChineseTextCentered("Pause", screenHeight/2 - 40, 48, YELLOW); 
            DrawChineseTextCentered("Press P to continue", screenHeight/2 + 30, 24, WHITE);
        }
        
        if (gameOver) {
            DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.85f));
            if (state == WAITING) {
                if (victory) DrawChineseTextCentered("You Win!", screenHeight/2 - 80, 48, GREEN);
                else DrawChineseTextCentered("Game Over", screenHeight/2 - 80, 48, RED);
                DrawText(TextFormat("FINAL SCORE: %d", score), screenWidth/2 - 100, screenHeight/2 - 30, 28, YELLOW);
                if ((int)(GetTime() * 2) % 2 == 0) {
                    DrawChineseTextCentered("Please Wait...", screenHeight/2 + 40, 36, WHITE);
                }
            } else if (state == RESULT) {
                DrawText(resultText, screenWidth/2 - MeasureText(resultText, 50)/2, screenHeight/2 - 80, 50, YELLOW);
                DrawText(TextFormat("ME: %d", score), screenWidth/2 - 80, screenHeight/2 - 20, 30, WHITE);
                DrawText(TextFormat("ENEMY: %d", enemyScore), screenWidth/2 - 80, screenHeight/2 + 20, 30, WHITE);
                DrawChineseTextCentered("Press R to restart", screenHeight/2 + 80, 24, Fade(WHITE, 0.7f));
            }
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
        EndDrawing();
    }
    CloseWindow();
    return 0;
}
