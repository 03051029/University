#include <iostream>

class ScoreCalculator {
public:
    //基础分
    int CalculateScore(int brickType) {
        switch (brickType) {
            case 1: return 10;//普通
            case 2: return 20;//金色
            case 3: return -5;//炸弹
        }
    }

    //连击分
    int CalculateScore(int brickType, int combo) {
        int baseScore = CalculateScore(brickType);
        return baseScore + combo * 2;
    }
};

int main() {
    ScoreCalculator calculator;
    
    //普通
    int normalScore = calculator.CalculateScore(1);
    std::cout << "击中普通砖块的得分: " << normalScore << std::endl;
    
    //金色+3连击
    int goldenComboScore = calculator.CalculateScore(2, 3);
    std::cout << "击中金色砖块+3连击时的得分: " << goldenComboScore << std::endl;
    
    return 0;
}
