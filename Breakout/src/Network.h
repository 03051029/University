#ifndef NETWORK_H
#define NETWORK_H

#include <sys/socket.h>
#include <arpa/inet.h>
#include <netinet/in.h>
#include <unistd.h>
#include <fcntl.h>
#include <cstdio>
#include <cstring>

// --- 数据包结构定义 (严格对齐，不跨平台出错) ---
#pragma pack(push, 1) 
struct GameState {
    float ballX, ballY;
    float hostPaddleX;   // 主机(底部)挡板的 X
    float clientPaddleX; // 客户端(顶部)挡板的 X
    int score;
    int lives;
    bool gameOver;
    bool victory;
    char brickActive[40]; // 0 或 1 表示砖块是否存活
};

struct ClientInput {
    float paddleX; // 客户端挡板的 X 坐标
};
#pragma pack(pop)

// --- 网络管理器 ---
class NetworkManager {
private:
    int sock;
    struct sockaddr_in serverAddr, clientAddr;
    bool isHost;
    bool initialized;

public:
    NetworkManager();
    ~NetworkManager();

    // asHost=true 表示创建主机，false 表示创建客户端
    bool Init(bool asHost, const char* ip = "127.0.0.1"); 
    
    // --- 客户端用 ---
    void SendInput(float paddleX);
    bool ReceiveState(GameState& outState);

    // --- 主机用 ---
    bool ReceiveInput(float& outPaddleX);
    void SendState(const GameState& state);

    void Close();
    bool IsHost() const { return isHost; }
};

#endif
