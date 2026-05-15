#include "Network.h"

NetworkManager::NetworkManager() : sock(-1), isHost(false), initialized(false) {}

NetworkManager::~NetworkManager() { Close(); }

bool NetworkManager::Init(bool asHost, const char* ip) {
    this->isHost = asHost;
    
    // 创建 UDP 套接字 (Linux标准写法)
    sock = socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
    if (sock < 0) {
        perror("创建套接字失败");
        return false;
    }

    // 设置为非阻塞模式
    int flags = fcntl(sock, F_GETFL, 0);
    fcntl(sock, F_SETFL, flags | O_NONBLOCK);

    serverAddr.sin_family = AF_INET;
    serverAddr.sin_port = htons(7777); 
    inet_pton(AF_INET, ip, &serverAddr.sin_addr);

    if (isHost) {
        if (bind(sock, (struct sockaddr*)&serverAddr, sizeof(serverAddr)) < 0) {
            perror("绑定端口失败");
            return false;
        }
        printf("[网络] 主机已启动，监听端口 7777...\n");
    } else {
        printf("[网络] 客户端已启动，连接目标: %s:7777\n", ip);
    }
    
    initialized = true;
    return true;
}

void NetworkManager::SendInput(float paddleX) {
    if (!initialized || isHost) return;
    ClientInput input = { paddleX };
    sendto(sock, &input, sizeof(input), 0, (struct sockaddr*)&serverAddr, sizeof(serverAddr));
}

bool NetworkManager::ReceiveState(GameState& outState) {
    if (!initialized || isHost) return false;
    socklen_t serverLen = sizeof(serverAddr);
    int recvLen = recvfrom(sock, &outState, sizeof(outState), 0, (struct sockaddr*)&serverAddr, &serverLen);
    return recvLen > 0;
}

bool NetworkManager::ReceiveInput(float& outPaddleX) {
    if (!initialized || !isHost) return false;
    ClientInput input;
    socklen_t clientLen = sizeof(clientAddr);
    int recvLen = recvfrom(sock, &input, sizeof(input), 0, (struct sockaddr*)&clientAddr, &clientLen);
    if (recvLen > 0) {
        outPaddleX = input.paddleX;
        return true;
    }
    return false;
}

void NetworkManager::SendState(const GameState& state) {
    if (!initialized || !isHost) return;
    sendto(sock, &state, sizeof(state), 0, (struct sockaddr*)&clientAddr, sizeof(clientAddr));
}

void NetworkManager::Close() {
    if (sock >= 0) {
        close(sock);
        sock = -1;
    }
}
