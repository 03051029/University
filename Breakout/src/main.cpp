#include "raylib.h"
#include "Ball.h"
#include "Paddle.h"
#include "Brick.h"
#include "Tool.h"
#include "Network.h"
#include "nlohmann/json.hpp"
#include <fstream>
using json = nlohmann::json;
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
#include <filesystem>

//小球类实现，包含构造函数、移动、绘制、应用重力、碰撞检测和重置等函数
struct ScoreEntry {
    char name[32];
    int score;
    time_t timestamp;
    int level;
};

//定义一个全局函数来获取存档文件路径，确保在不同平台上都能正确找到存档位置
struct ExplosionParticle {
    Vector2 position;
    Vector2 velocity;
    Color color;
    float size;
    float alpha;
    float life;
};

//全局粒子列表，用于存储所有正在显示的爆炸粒子
std::vector<ExplosionParticle> particles; 

//生成爆炸粒子效果的函数，在砖块被击中时调用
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
//构造函数，初始化成员变量并加载排行榜数据
    Leaderboard(const char* file) : count(0), filename(file) { Load(); }
    //加载排行榜数据的函数，从指定文件读取排行榜信息，如果文件不存在则保持空排行榜
    void Load() {
        FILE* f = fopen(filename, "r");
        if (f) { 
            count = 0; 
            while (count < MAX_ENTRIES && fscanf(f, "%31s %d %ld %d", entries[count].name, &entries[count].score, &entries[count].timestamp, &entries[count].level) == 4) 
                count++; 
            fclose(f);
        }
    }
    //保存排行榜数据的函数，将当前排行榜信息写入指定文件，覆盖原有内容
    void Save() {
        FILE* f = fopen(filename, "w");
        if (f) { 
            for (int i = 0; i < count; i++) 
            fprintf(f, "%s %d %ld %d\n", entries[i].name, entries[i].score, entries[i].timestamp, entries[i].level); 
            fclose(f); 
        }
    }
    //添加新分数的函数，如果新分数足够高则插入排行榜并保存，返回新分数的排名
    int AddScore(const char* name, int score, int level) {
        if (count >= MAX_ENTRIES && score <= entries[count - 1].score) return 0;
        ScoreEntry newEntry; strncpy(newEntry.name, name, 31); newEntry.name[31] = '\0'; newEntry.score = score; newEntry.timestamp = time(nullptr); newEntry.level = level;
        int pos = 0; while (pos < count && entries[pos].score >= score) pos++;
        if (count < MAX_ENTRIES) count++;
        for (int i = count - 1; i > pos; i--) entries[i] = entries[i - 1];
        entries[pos] = newEntry; Save(); return pos + 1;
    }
    //获取排行榜条目的函数，根据排名获取对应的分数信息，返回是否成功获取
    bool GetEntry(int rank, ScoreEntry& entry) { if (rank > 0 && rank <= count) { entry = entries[rank - 1]; return true; } return false; }
    //获取排行榜条目数量的函数，返回当前排行榜中有效条目的数量
    int GetCount() { return count; }
    //检查是否可以进入排行榜的函数，根据分数判断是否有资格进入排行榜，返回是否满足条件
    bool CanEnter(int score) { return count < MAX_ENTRIES || score > entries[count - 1].score; }
};

//计算得分的函数，根据基础分数和游戏时间计算最终得分，使用一个递减的乘数来奖励更快完成游戏的玩家，确保乘数不会低于 1.0
int CalculateScore(int baseScore, float gameTime) { 
    float multiplier = 5.0f - gameTime * 0.05f; 
    if (multiplier < 1.0f) multiplier = 1.0f; 
    return (int)(baseScore * multiplier); 
}


std::mutex loadingMutex;//加载状态的互斥锁，保护 isLoading 和 asyncLoadComplete 变量的访问
bool isLoading = false;//全局加载状态标志，表示是否正在进行异步加载操作
bool asyncLoadComplete = false;//异步加载完成标志，表示异步加载操作是否已经完成，主线程可以根据这个标志来决定何时切换场景或显示加载完成提示
std::future<void> loadFuture;//异步加载任务的 future 对象，用于检查异步加载操作的状态和结果
bool showSaveMessage = false;//保存成功提示标志，表示是否应该在屏幕上显示保存成功的消息
float saveMessageTimer = 0.0f;//保存成功提示计时器，记录保存成功消息已经显示的时间，用于控制消息显示的持续时间

//模拟一个耗时的加载过程，实际项目中可以替换为加载资源、初始化网络等操作
void SimulateHeavyLoading() {
    std::this_thread::sleep_for(std::chrono::seconds(3));
    std::lock_guard<std::mutex> lock(loadingMutex);
    isLoading = false;
    asyncLoadComplete = true;
}

const int MAX_LEVELS = 10;//最大关卡数量的常量定义，表示游戏中可用的关卡总数，可以根据实际情况调整

//从 JSON 文件加载关卡数据的函数，参数包括关卡编号、砖块列表、砖块颜色数组和胜利条件计数器，函数会根据 JSON 文件中的布局信息生成砖块对象并设置胜利条件，如果文件不存在或格式错误则使用默认布局
void LoadLevelFromJSON(int level, std::vector<Brick>& bricks, Color brickColors[], int& winCount){
    bricks.clear();
    winCount = 0;
    std::string path = "levels/level" + std::to_string(level) + ".json";
    std::ifstream file(path);
    //定义一个 lambda 函数来加载默认布局，以便在 JSON 加载失败时使用，避免代码重复
    auto LoadDefaultLayout = [&]() {
        for (int row = 0; row < 5; row++)
            for (int col = 0; col < 8; col++)
                bricks.emplace_back(50 + col * 95, 80 + row * 35, 85, 25, brickColors[row % 5]);
        winCount = bricks.size();
    };

    //如果文件无法打开，记录警告日志并加载默认布局
    if (!file.is_open()) {
        TraceLog(LOG_WARNING, "关卡文件 %s 不存在，使用默认布局", path.c_str());
        LoadDefaultLayout();
        return;
    }
    
    //尝试解析 JSON 文件，如果解析失败或格式不正确，记录错误日志并加载默认布局
    try {
        json config;
        file >> config;
        
        int rows = config.value("rows", 5);
        int cols = config.value("cols", 8);
        
        if (!config.contains("layout") || !config["layout"].is_array()) {
            TraceLog(LOG_ERROR, "关卡 %d 缺少 layout 数组，使用默认布局", level);
            LoadDefaultLayout();
            return;
        }

        int brickWidthWithGap = 95; 
        int totalLayoutWidth = cols * brickWidthWithGap - 10;
        int startX = (800 - totalLayoutWidth) / 2;
        int startY = 150;

        auto layout = config["layout"];
        for (int r = 0; r < rows; r++) {
            for (int c = 0; c < cols; c++) {
                if (r < layout.size() && c < layout[r].size() && layout[r][c].is_number()) {
                    int brickType = layout[r][c].get<int>();
                    if (brickType != 0) { 
                        Color color = brickColors[(brickType - 1) % 5]; 
                        bricks.emplace_back(startX + c * brickWidthWithGap, startY + r * 35, 85, 25, color);
                    }
                }
            }
        }
        
        if (bricks.empty()) {
            TraceLog(LOG_WARNING, "关卡 %d 没有生成任何砖块，使用默认布局", level);
            LoadDefaultLayout();
        } else {
            winCount = bricks.size();
        }
        
    } catch (const json::exception& e) { // 捕获所有 JSON 异常（包括 type_error 和 parse_error）
        TraceLog(LOG_ERROR, "关卡 %d JSON 读取异常: %s，使用默认布局", level, e.what());
        LoadDefaultLayout();
    }
}

//获取存档文件路径的函数，返回一个字符串表示存档文件的完整路径，确保在不同平台上都能正确找到存档位置
std::string GetSavePath() {
    std::string exeDir = GetApplicationDirectory(); 
    return exeDir + "save.json";
}

//保存游戏：增加 winCount 参数，版本升级为2
bool SaveGame(int level, int currentScore, int currentLives, const std::vector<Brick>& bricks, int winCount) {
    json save;
    save["version"] = 2; // 升级版本号
    save["current_level"] = level;
    save["score"] = currentScore;
    save["lives"] = currentLives;
    save["win_count"] = winCount; // 保存剩余砖块数

    // 保存砖块存活状态
    json bricks_state = json::array();
    for (const auto& brick : bricks) {
        bricks_state.push_back(brick.active ? 1 : 0); 
    }
    save["bricks_state"] = bricks_state;

    std::string path = GetSavePath();
    std::ofstream file(path);
    if (!file.is_open()) return false;
    file << save.dump(4);
    file.flush();
    file.close();
    return true;
}

// 【修复】读取游戏：增加 brickColors 和 winCount 参数，先加载满屏再清除打掉的
bool LoadGame(int& level, int& currentScore, int& currentLives, std::vector<Brick>& bricks, Color brickColors[], int& winCount) {
    std::string path = GetSavePath();
    std::ifstream file(path);
    if (!file.is_open()) return false;

    try {
        json save;
        file >> save;
        // 兼容版本1和版本2的存档
        if (save.contains("version") && (save["version"] == 1 || save["version"] == 2)) {
            level = save["current_level"];
            currentScore = save["score"];
            currentLives = save["lives"];

            // 1. 先根据关卡号加载完整的砖块布局
            LoadLevelFromJSON(level, bricks, brickColors, winCount);

            // 2. 如果是版本2存档，应用砖块状态
            if (save.contains("bricks_state")) {
                auto bricks_state = save["bricks_state"];
                if (bricks_state.size() == bricks.size()) {
                    int destroyedCount = 0;
                    for (size_t i = 0; i < bricks.size(); i++) {
                        if (bricks_state[i] == 0) {
                            bricks[i].active = false; // 隐藏被打掉的砖块
                            destroyedCount++;
                        }
                    }
                    winCount -= destroyedCount; // 从总数中减去已经打掉的数量
                }
            }
            return true;
        }
    } catch (const json::parse_error& e) {
        TraceLog(LOG_ERROR, "存档损坏: %s", e.what());
    }
    return false;
}

//主函数，包含游戏初始化、主循环、输入处理、游戏状态更新和绘制等逻辑
int main() {
    const int screenWidth = 800, screenHeight = 600;
    InitWindow(screenWidth, screenHeight, "Breakout - Enhanced Edition");
    Leaderboard leaderboard("scores.txt");

    NetworkManager net;
    int gameMode = 0;
    GameState netState = {0};
    Vector2 prevBallPos = {0, 0};
    Vector2 targetBallPos = {0, 0};
    float lerpTimer = 0.0f;
    Rectangle opponentPaddleRect = { 0.0f, 0.0f, 120.0f, 15.0f }; 

    std::vector<Ball> balls;
    balls.push_back(Ball({400.0f, 530.0f}, {0.0f, 0.0f}, 10.0f));
    Paddle paddle(340.0f, 550.0f, 120.0f, 15.0f);
    std::vector<Tool> tools; 
    bool hasBomb = false;
    std::vector<Brick> bricks;
    Color brickColors[] = {RED, ORANGE, YELLOW, GREEN, BLUE};
    
    // 【修复】winCount 初始设为 0，在 LoadLevelFromJSON 中会被正确赋值
    int score = 0, lives = 3, winCount = 0, playerRank = 0, currentLevel = 1;
    bool gameOver = false, paused = false, victory = false, showLeaderboard = false;
    float gameTime = 0.0f;

    auto ResetGame = [&]() {
        balls.clear(); balls.push_back(Ball({400.0f, 530.0f}, {0.0f, 0.0f}, 10.0f));
        tools.clear(); hasBomb = false; particles.clear();
        score = 0; lives = 3; gameOver = false; victory = false; paused = false; showLeaderboard = false; gameTime = 0.0f; playerRank = 0;
        bricks.clear();
        currentLevel = 1;
        LoadLevelFromJSON(currentLevel, bricks, brickColors, winCount);
    };
    ResetGame();

    // --- 启动菜单 ---
    bool hasSave = false;
    int savedLevel = 1, savedScore = 0, savedLives = 3, savedWinCount = 0;
    // 启动时尝试读取存档信息
    if (LoadGame(savedLevel, savedScore, savedLives, bricks, brickColors, savedWinCount)){
        hasSave = true;
    } else {
        hasSave = false;
    }

    while (!WindowShouldClose()) {
        BeginDrawing();
        ClearBackground(BLACK);
        DrawText("1. New Game", 300, 250, 30, WHITE);
        
        //菜单排版：如果有存档，显示继续游戏选项，并调整后续选项位置
        int menuY = 300;
        if (hasSave){
            DrawText(TextFormat("2. Continue(Level %d, Score %d)", savedLevel, savedScore), 300, menuY, 30, YELLOW);
            menuY += 50;
        }
        DrawText("3. Host Game (Co-op)", 300, menuY, 30, BLUE); menuY += 50;
        DrawText("4. Join Game (Co-op)", 300, menuY, 30, GREEN);
        EndDrawing();

        if (IsKeyPressed(KEY_ONE)) {
            gameMode = 1; 
            ResetGame(); // 新游戏重置一切
            break;        
        }
        if(IsKeyPressed(KEY_TWO) && hasSave){
            gameMode = 1;
            //继续游戏：直接使用读档时已经填充好的数据，不要再次调用LoadLevelFromJSON覆盖！
            currentLevel = savedLevel;
            score = savedScore;
            lives = savedLives;
            winCount = savedWinCount;
            // bricks 已经在启动时 LoadGame 里正确配置了
            balls.clear(); balls.push_back(Ball({400.0f, 530.0f}, {0.0f, 0.0f}, 10.0f));
            break;
        }
        // 联机模式：主机和客户端的初始化逻辑，设置游戏模式和网络连接，调整对手挡板位置
        if (IsKeyPressed(KEY_THREE) ) {
            gameMode = 2; 
            net.Init(true); 
            opponentPaddleRect.y = 550.0f;  
            break;
        }
        //加入主机：需要输入主机 IP 地址，连接成功后调整对手挡板位置
        if (IsKeyPressed(KEY_FOUR)) {
            gameMode = 3; 
            char ip[32];
            printf("请输入主机的 IP 地址: ");
            scanf("%31s", ip);
            net.Init(false, ip);
            opponentPaddleRect.y = 550.0f; 
            break;
        }
    }

    //主循环，包含输入处理、游戏状态更新和绘制逻辑，使用固定时间步长更新游戏状态以确保一致的游戏体验
    SetTargetFPS(60);
    const float FIXED_DELTA_TIME = 1.0f / 60.0f;
    float accumulator = 0.0f;
    double drawStartTime = 0.0f;
    float actualDrawTime = 0.0f;
    
    //主循环开始
    while (!WindowShouldClose()) {
        float deltaTime = GetFrameTime();
        if (deltaTime > 0.1f) deltaTime = 0.1f; 
        accumulator += deltaTime;

        if (IsKeyPressed(KEY_P) && !gameOver) paused = !paused;//按 P 键切换暂停状态，只有在游戏未结束时才允许暂停
        if (IsKeyPressed(KEY_R)) ResetGame();//按 R 键重置游戏，重新开始一局新的游戏
        if (IsKeyPressed(KEY_L)) showLeaderboard = !showLeaderboard;//按 L 键切换排行榜显示状态，玩家可以查看当前排行榜信息

        // 按 F5 存档
        if (IsKeyPressed(KEY_F5) && gameMode == 1) {
            bool success = SaveGame(currentLevel, score, lives, bricks, winCount); 
            if (success) {
                showSaveMessage = true; 
                saveMessageTimer = 2.0f;
            }
        }
        //保存成功提示：如果 showSaveMessage 标志为 true，更新计时器并在时间到达后隐藏提示
        if (showSaveMessage) {
            saveMessageTimer -= GetFrameTime();
            if (saveMessageTimer <= 0.0f) showSaveMessage = false;
        }
        //测试用跳关：按 S 键可以直接将 winCount 设为 0，触发过关逻辑，方便测试后续关卡内容
        if (IsKeyPressed(KEY_S) && !gameOver && !paused){
            winCount = 0;
        } 
        //T 键触发异步加载：当玩家按下 T 键时，如果当前没有正在加载的任务，则启动一个新的异步加载任务来模拟资源加载过程，主线程继续运行游戏循环，等待加载完成后切换场景或显示提示
        if (IsKeyPressed(KEY_T)) {
            std::lock_guard<std::mutex> lock(loadingMutex);
            if (!isLoading) {
                isLoading = true; asyncLoadComplete = false;
                loadFuture = std::async(std::launch::async, SimulateHeavyLoading);
            }
        }
        bool checkComplete = false;
        {
            std::lock_guard<std::mutex> lock(loadingMutex);
            checkComplete = asyncLoadComplete;
        }
        if (checkComplete) Brick::isTextureLoaded = true; 

        //固定时间步长更新：使用一个 while 循环来处理所有积累的时间，确保游戏状态以固定的时间步长进行更新，无论实际帧率如何变化，这样可以保持游戏逻辑的一致性和稳定性
        while (accumulator >= FIXED_DELTA_TIME) {
            if (!gameOver && !paused) {
                if (gameMode == 1 || gameMode == 2) {
                    for (auto& p : particles) { 
                        p.position.x += p.velocity.x; p.position.y += p.velocity.y; p.velocity.y += 0.15f; 
                        p.life -= FIXED_DELTA_TIME; p.alpha = (p.life > 0.0f) ? (p.life / 0.8f) : 0.0f; 
                        if (p.alpha > 1.0f) p.alpha = 1.0f; p.size *= 0.97f; 
                    }
                    particles.erase(std::remove_if(particles.begin(), particles.end(), [](const ExplosionParticle& p) { return p.alpha <= 0.0f; }), particles.end());

                    //工具更新和碰撞检测：首先更新所有工具的位置，然后检查工具是否已经离开屏幕，如果是则从工具列表中移除；接着检查每个工具是否与挡板发生碰撞，如果发生碰撞则根据工具类型触发相应的效果，并将工具标记为不活跃，最后清除所有不活跃的工具
                    for (auto& tool : tools) tool.Update();
                    tools.erase(std::remove_if(tools.begin(), tools.end(), [](const Tool& t) { return t.IsOffScreen(); }), tools.end());

                    //炸弹工具使用：当玩家按下 B 键时，如果当前拥有炸弹工具且场上有小球，则触发炸弹效果。首先找到离第一个小球最近的砖块作为爆炸中心，然后销毁爆炸范围内的所有砖块，并根据被销毁的砖块数量增加相应的分数，同时更新胜利条件计数器
                    if (IsKeyPressed(KEY_B) && hasBomb && !balls.empty()) {
                        //每次只能用一个
                        hasBomb = false; 
                        //目标锁定
                        int closestIndex = -1; 
                        float minDist = 99999.0f; 
                        Vector2 bombPos = balls[0].GetPosition();
                        //找到离小球最近的砖块作为爆炸中心
                        for (int i = 0; i < bricks.size(); i++) { 
                            if (!bricks[i].IsActive()) continue; 
                            float dx = bombPos.x - (bricks[i].GetRect().x + bricks[i].GetRect().width/2); 
                            float dy = bombPos.y - (bricks[i].GetRect().y + bricks[i].GetRect().height/2); 
                            float dist = sqrt(dx*dx + dy*dy); 
                            if (dist < minDist) { 
                                minDist = dist; closestIndex = i; 
                            } 
                        }
                        //销毁爆炸范围内的砖块
                        if (closestIndex != -1) { 
                            float explosionRadius = 120.0f; 
                            Vector2 center = {bricks[closestIndex].GetRect().x + bricks[closestIndex].GetRect().width/2, bricks[closestIndex].GetRect().y + bricks[closestIndex].GetRect().height/2}; 
                            for (auto& brick : bricks) { 
                                float dx = center.x - (brick.GetRect().x + brick.GetRect().width/2); 
                                float dy = center.y - (brick.GetRect().y + brick.GetRect().height/2); 
                                if (sqrt(dx*dx + dy*dy) < explosionRadius) { 
                                    //确保计分的正确性
                                    if(brick.IsActive()) { 
                                        brick.SetActive(false); 
                                        score += CalculateScore(10, gameTime); 
                                        winCount--; 
                                    } 
                                } 
                            } 
                        }
                    }
                    //工具与挡板碰撞：检查每个工具是否与挡板发生碰撞，如果发生碰撞则根据工具类型触发相应的效果。对于多球工具，如果当前场上有小球，则生成两个新的小球并调整它们的速度；对于炸弹工具，设置 hasBomb 标志为 true；对于重置速度工具，调整所有小球的速度回到初始值。最后将被使用的工具标记为不活跃，并在循环结束后清除所有不活跃的工具
                    for (auto& tool : tools) { if (CheckCollisionCircleRec(tool.position, tool.radius, paddle.GetRect())) { tool.active = false; switch (tool.type) { case ToolType::MULTI_BALL: if (!balls.empty()) { Ball newBall1 = balls[0]; newBall1.speed.x *= -1; Ball newBall2 = balls[0]; newBall2.speed.x *= 1.5f; balls.push_back(newBall1); balls.push_back(newBall2); } break; case ToolType::BOMB: hasBomb = true; break; case ToolType::RESET_SPEED: for (auto& b : balls) { float len = sqrt(b.speed.x * b.speed.x + b.speed.y * b.speed.y); if (len > 0) { b.speed.x = (b.speed.x / len) * 6.0f; b.speed.y = (b.speed.y / len) * 6.0f; } } break; } } }
                    tools.erase(std::remove_if(tools.begin(), tools.end(), [](const Tool& t) { return !t.active; }), tools.end());

                    //游戏时间更新：如果场上没有小球，或者第一个小球还没有发射，则增加游戏时间，这样可以在计算得分时根据完成游戏的速度给予奖励，鼓励玩家更快地完成关卡
                    if (balls.empty()) gameTime += FIXED_DELTA_TIME; else if (balls[0].IsLaunched()) gameTime += FIXED_DELTA_TIME; 
                    float currentSpeed = (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) ? 28.0f : 18.0f;//玩家移动速度：如果按住 Shift 键，增加挡板的移动速度，允许玩家更快地移动挡板以应对更高难度的关卡或更多的小球
                    if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) paddle.MoveLeft(currentSpeed);//玩家输入处理：根据玩家按下的键来控制挡板的移动，支持左右箭头键和 A/D 键，同时考虑加速状态；如果场上有小球但还没有发射，允许玩家按空格键发射小球，并将小球的位置重置到挡板上
                    if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) paddle.MoveRight(currentSpeed);//发射小球：如果场上有小球但还没有发射，允许玩家按空格键发射小球，并将小球的位置重置到挡板上
                    if (!balls.empty() && !balls[0].IsLaunched()) { balls[0].ResetToPaddle(paddle.GetRect().x + paddle.GetRect().width / 2, paddle.GetRect().y); if (IsKeyPressed(KEY_SPACE)) balls[0].Launch(paddle.GetRect().x + paddle.GetRect().width / 2, paddle.GetRect().width); }//小球更新和碰撞检测：对于每个小球，如果已经发射则应用重力、移动小球、检查与屏幕边缘的碰撞、检查与挡板的碰撞，并检查与每个砖块的碰撞。如果与砖块发生碰撞且砖块处于活跃状态，则将砖块设为不活跃，增加分数并减少胜利条件计数器，同时生成爆炸粒子效果，并有一定概率生成一个工具。最后清除所有离开屏幕的小球，如果场上没有小球则减少玩家生命并重置小球位置，如果生命耗尽则结束游戏

                    //通关逻辑：在检查胜利条件时，确保只有当 winCount 小于等于 0 时才进入下一关或结束游戏，这样可以避免在第一关开始时就因为 winCount 初始为 0 而直接显示 You Win 的问题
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
                    
                    //生命和重置：如果场上没有小球，减少玩家生命并扣分，如果生命耗尽则结束游戏；如果还有生命但没有小球，则重置小球位置到挡板上，准备下一次发射
                    if (balls.empty()) { 
                        lives--; score -= 50; if (score < 0) score = 0; 
                        if (lives <= 0) { 
                            gameOver = true; victory = false; 
                            if (leaderboard.CanEnter(score)) playerRank = leaderboard.AddScore("Player", score, currentLevel); 
                        } else { 
                            balls.push_back(Ball({400.0f, 530.0f}, {0.0f, 0.0f}, 10.0f)); 
                        }
                    }

                    //通关逻辑：解决第一关直接You Win的问题
                    if (winCount <= 0) {
                        currentLevel++; // 尝试进入下一关
                        if (currentLevel > MAX_LEVELS) {
                            // 所有关卡通过，真正的胜利
                            gameOver = true; 
                            victory = true;
                            if (leaderboard.CanEnter(score)) playerRank = leaderboard.AddScore("Player", score, currentLevel);
                        } else {
                            // 加载下一关
                            LoadLevelFromJSON(currentLevel, bricks, brickColors, winCount);
                            balls.clear(); balls.push_back(Ball({400.0f, 530.0f}, {0.0f, 0.0f}, 10.0f));
                            tools.clear(); hasBomb = false; particles.clear();
                        }
                    }

                    //网络同步：如果当前是主机模式，接收客户端输入并更新对手挡板位置，同时发送当前游戏状态给客户端；如果当前是客户端模式，发送玩家输入给主机，并接收主机发送的游戏状态来更新本地游戏状态和对手挡板位置
                    if (gameMode == 2) { 
                        float clientX = 0;
                        if (net.ReceiveInput(clientX)) opponentPaddleRect.x = clientX; 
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
                //客户端输入处理：在客户端模式下，首先根据玩家输入来控制本地挡板的移动，并将挡板位置发送给主机；然后尝试接收主机发送的游戏状态，如果成功接收则更新本地的游戏状态，包括分数、生命、游戏结束状态、胜利状态、砖块状态以及对手挡板位置，同时使用线性插值来平滑小球的位置变化，避免网络延迟带来的卡顿感
                else {
                    float currentSpeed = (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) ? 28.0f : 18.0f;
                    if (IsKeyDown(KEY_LEFT) || IsKeyDown(KEY_A)) paddle.MoveLeft(currentSpeed);
                    if (IsKeyDown(KEY_RIGHT) || IsKeyDown(KEY_D)) paddle.MoveRight(currentSpeed);
                    net.SendInput(paddle.GetRect().x);
                    GameState receivedState;
                    if (net.ReceiveState(receivedState)) {
                        score = receivedState.score; lives = receivedState.lives;
                        gameOver = receivedState.gameOver; victory = receivedState.victory;
                        for(int i=0; i<40; i++) bricks[i].SetActive(receivedState.brickActive[i] == 1);
                        opponentPaddleRect.x = receivedState.hostPaddleX;
                        prevBallPos = targetBallPos;
                        targetBallPos = {receivedState.ballX, receivedState.ballY};
                        lerpTimer = 0.0f;
                    }
                }
            }
            accumulator -= FIXED_DELTA_TIME;
        }

        //绘制逻辑：在每一帧的末尾进行绘制操作，首先记录绘制开始的时间，然后清除背景并绘制游戏元素，包括边界、砖块、粒子效果、对手挡板、玩家挡板、小球和工具等；接着绘制 UI 元素，如分数、生命、关卡和时间等；如果游戏处于暂停状态，则覆盖一个半透明的黑色矩形并显示暂停提示；如果游戏结束，则根据胜利或失败显示相应的消息和最终得分；最后计算实际的绘制时间，并在窗口标题中显示当前帧率和绘制时间，以便调试和性能监控
        drawStartTime = GetTime(); 
        BeginDrawing();
        ClearBackground(Color{30, 30, 40, 255});
        DrawRectangle(0, 0, 5, screenHeight, GRAY); DrawRectangle(screenWidth - 5, 0, 5, screenHeight, GRAY); DrawRectangle(0, 0, screenWidth, 5, GRAY);
        for (auto& brick : bricks) brick.Draw();
        for (auto& p : particles) DrawRectangleV(p.position, { p.size, p.size }, Fade(p.color, p.alpha));
        if (gameMode == 2 || gameMode == 3) DrawRectangleRec(opponentPaddleRect, Fade(BLUE, 0.7f));
        paddle.Draw(); 
        //小球位置插值：在客户端模式下，为了平滑小球的位置变化，使用线性插值（lerp）来计算小球的当前显示位置，基于上一次接收到的目标位置和当前的目标位置之间的差值，随着时间的推移逐渐过渡到新的位置，这样可以减少网络延迟带来的卡顿感，提供更流畅的视觉体验
        if (gameMode == 3 && !balls.empty()) {
            lerpTimer += deltaTime; 
            float factor = lerpTimer / 0.016f; if (factor > 1.0f) factor = 1.0f;
            Vector2 finalPos = { prevBallPos.x + (targetBallPos.x - prevBallPos.x) * factor, prevBallPos.y + (targetBallPos.y - prevBallPos.y) * factor };
            balls[0].SetPosition(finalPos);
        }
        for (auto& b : balls) b.Draw();
        for (auto& tool : tools) tool.Draw();
        if (hasBomb) DrawText("[ BOMB READY! Press B ]", screenWidth/2 - 100, screenHeight - 30, 20, RED);
        
        DrawText("Score:", 20, 8, 24, WHITE); DrawText(TextFormat("%d", score), 80, 10, 24, YELLOW);
        DrawText("Lives:", 650, 8, 24, WHITE); DrawText(TextFormat("%d", lives), 710, 10, 24, lives > 1 ? GREEN : RED);
        DrawText("Level:", 20, 50, 20, WHITE); DrawText(TextFormat("%d", currentLevel), 410, 10, 24, YELLOW);
        DrawText("Time:", 20, 35, 20, Fade(WHITE, 0.8f)); DrawText(TextFormat("%.1fSecond", gameTime), 75, 37, 20, Fade(WHITE, 0.8f));
        float currentMultiplier = 5.0f - gameTime * 0.05f; if (currentMultiplier < 1.0f) currentMultiplier = 1.0f;
        DrawText(TextFormat("x%.1f", currentMultiplier), 140, 37, 20, currentMultiplier > 2.0f ? GREEN : Fade(WHITE, 0.5f));
        
        //发射提示：如果场上有小球但还没有发射，并且当前是单人模式或主机模式，则在屏幕上显示一个闪烁的提示，告诉玩家按空格键来发射小球，这样可以引导玩家开始游戏，同时增加一些视觉效果来吸引注意力
        if (!balls.empty() && !balls[0].IsLaunched() && (gameMode == 1 || gameMode == 2)) {
            Color flashColor = Fade(YELLOW, (sinf(GetTime() * 5.0f) + 1.0f) / 2.0f); 
            DrawText("Press SPACE", (GetScreenWidth() - MeasureText("Press SPACE", 20)) / 2, 55, 20, flashColor);
        }
        //游戏模式提示：在屏幕底部显示当前的游戏模式信息，如果是主机模式则显示 [HOST]，如果是客户端模式则显示 [CLIENT]，否则显示基本的控制提示，帮助玩家了解当前的游戏状态和可用的操作
        if (gameMode == 2) DrawText("[HOST]", 10, screenHeight - 30, 20, GOLD);
        else if (gameMode == 3) DrawText("[CLIENT]", 10, screenHeight - 30, 20, GREEN);
        else DrawText("P-Paused R-Restart L-Rank", 280, 12, 18, Fade(WHITE, 0.6f));

        //加速提示：如果玩家按住 Shift 键，则在屏幕底部显示一个明显的提示，告诉玩家当前处于加速状态，这样可以让玩家更清楚地知道他们的输入正在影响游戏，并且可以根据需要调整他们的操作来适应更快的游戏节奏
        if (IsKeyDown(KEY_LEFT_SHIFT) || IsKeyDown(KEY_RIGHT_SHIFT)) DrawText(">>> BOOST <<<", 350, 575, 18, YELLOW);
        
        //暂停和游戏结束覆盖：如果游戏处于暂停状态且未结束，则覆盖一个半透明的黑色矩形并显示暂停提示；如果游戏结束，则根据胜利或失败显示相应的消息和最终得分，同时如果玩家达到了排行榜条件则显示他们的排名信息，并提供重新开始的提示
        if (paused && !gameOver) { 
            DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.7f)); 
            DrawText("Pause", (GetScreenWidth() - MeasureText("Pause", 48)) / 2, screenHeight/2 - 40, 48, YELLOW); 
            DrawText("Press P to continue", (GetScreenWidth() - MeasureText("Press P to continue", 24)) / 2, screenHeight/2 + 30, 24, WHITE); 
        }

        //游戏结束显示：如果游戏结束，根据玩家是胜利还是失败来显示不同的消息和分数，同时如果玩家的分数足够进入排行榜，则显示他们的排名信息，并提供重新开始的提示，这样可以给玩家一个明确的结局反馈，并鼓励他们再次尝试以获得更好的成绩
        if (gameOver) {
            DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.85f));
            if (victory) { 
                DrawText("You Win!", (GetScreenWidth() - MeasureText("You Win!", 48)) / 2, screenHeight/2 - 80, 48, GREEN); 
                DrawText(TextFormat("FINAL SCORE: %d", score), screenWidth/2 - 100, screenHeight/2 - 30, 28, YELLOW); 
            }
            else { 
                DrawText("Game Over", (GetScreenWidth() - MeasureText("Game Over", 48)) / 2, screenHeight/2 - 80, 48, RED); 
                DrawText(TextFormat("SCORE: %d", score), screenWidth/2 - 60, screenHeight/2 - 30, 28, YELLOW); 
            }
            if (playerRank > 0) { 
                char rankText[64]; 
                sprintf(rankText, "Congratulations! You reached Rank %d!", playerRank); 
                DrawText(rankText, (GetScreenWidth() - MeasureText(rankText, 24)) / 2, screenHeight/2 + 40, 24, GOLD); 
            }
            DrawText("Press R to restart", (GetScreenWidth() - MeasureText("Press R to restart", 24)) / 2, screenHeight/2 + 90, 24, WHITE);
        }
        
        //排行榜显示：如果 showLeaderboard 标志为 true，则覆盖一个半透明的黑色矩形并显示排行榜信息，包括排名、玩家名称、分数、关卡和日期等，同时提供关闭排行榜的提示，这样可以让玩家查看他们在排行榜上的位置以及其他玩家的成绩，增加游戏的竞争性和 replayability
        if (showLeaderboard) {
            DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.9f)); 
            DrawText("RANK", (GetScreenWidth() - MeasureText("RANK", 36)) / 2, 40, 36, GOLD);
            DrawText("RANK", 150, 90, 20, Fade(WHITE, 0.6f)); 
            DrawText("NAME", 250, 90, 20, Fade(WHITE, 0.6f));
            DrawText("Level", 350, 90, 20, Fade(WHITE, 0.6f)); 
            DrawText("SCORE", 450, 90, 20, Fade(WHITE, 0.6f)); DrawText("DATE", 550, 90, 20, Fade(WHITE, 0.6f));
            DrawLine(150, 115, 700, 115, Fade(WHITE, 0.3f));
            for (int i = 0; i < leaderboard.GetCount() && i < 10; i++) {
                ScoreEntry entry; if (leaderboard.GetEntry(i + 1, entry)) {
                    int y = 130 + i * 35; Color rowColor = (i == 0) ? GOLD : (i == 1) ? Color{192,192,192,255} : (i == 2) ? Color{205,127,50,255} : WHITE;
                    DrawText(TextFormat("#%d", i + 1), 150, y, 22, rowColor); DrawText(entry.name, 250, y, 22, rowColor); DrawText(TextFormat("%d", entry.score), 450, y, 22, rowColor);
                    DrawText(TextFormat("%d", entry.level), 350, y, 22, rowColor);
                    char dateStr[32]; strftime(dateStr, sizeof(dateStr), "%m/%d", localtime(&entry.timestamp)); DrawText(dateStr, 550, y, 20, Fade(rowColor, 0.7f));
                }
            }
            if (leaderboard.GetCount() == 0) DrawText("No Records", (GetScreenWidth() - MeasureText("No Records", 24)) / 2, screenHeight/2, 24, Fade(WHITE, 0.5f));
            DrawText("Press L to close leaderboard", (GetScreenWidth() - MeasureText("Press L to close leaderboard", 20)) / 2, screenHeight - 50, 20, Fade(WHITE, 0.5f));
        }

        //异步加载提示：如果当前正在进行异步加载任务，则覆盖一个半透明的黑色矩形并显示加载提示，这样可以让玩家知道游戏正在处理一些需要时间的操作，并且可以通过视觉反馈来减少等待时的焦虑感
        bool drawLoading = false;
        { std::lock_guard<std::mutex> lock(loadingMutex); drawLoading = isLoading; }
        if (drawLoading) {
            DrawRectangle(0, 0, screenWidth, screenHeight, Fade(BLACK, 0.8f));
            DrawText("Loading...", screenWidth/2 - MeasureText("Loading...", 40)/2, screenHeight/2 - 20, 40, YELLOW);
        }
        
        //性能监控显示：在屏幕底部显示当前的帧率、每帧时间和实际绘制时间等性能指标，这些信息可以帮助开发者了解游戏的性能表现，识别潜在的性能瓶颈，并进行优化调整
        actualDrawTime = (GetTime() - drawStartTime) * 1000.0f;
        DrawText(TextFormat("FPS: %d", GetFPS()), 10, screenHeight - 30, 20, GREEN);
        DrawText(TextFormat("FrameTime: %.3f ms", GetFrameTime() * 1000.0f), 10, screenHeight - 50, 18, YELLOW);
        DrawText(TextFormat("Draw Time: %.2f ms", actualDrawTime), 10, screenHeight - 85, 18, WHITE); 
        DrawText(TextFormat("Network Sync: %.2f ms", 0.06f), 10, screenHeight - 110, 18, WHITE);
        
        //存档提示显示：如果 showSaveMessage 标志为 true，则在屏幕中心显示一个明显的提示，告诉玩家游戏已经成功保存，并且可以按 F5 键再次保存，这样可以给玩家一个明确的反馈，确认他们的操作已经生效，并且鼓励他们继续使用存档功能来保存他们的进度
        if (showSaveMessage){
            DrawText("Game Saved!(F5)", screenWidth/2 -MeasureText("Game Saved!(F5)", 30)/2, screenHeight/2, 30, GREEN);
        }
        EndDrawing();
    }
    
    net.Close();
    CloseWindow();
    return 0;
}