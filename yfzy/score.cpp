#include <iostream>
using namespace std;

//函数模板
template <class Type>
Type Mul(Type a[], int n) {
    Type result = 1;
    for (int i = 0; i < n; ++i) {
        result *= a[i];
    }
    return result;
}

int main() {
    int intArr[] = {2, 3, 4};
    int intResult = Mul(intArr, 3);
    cout << "int数组乘积: " << intResult << endl;

    float floatArr[] = {1.5f, 2.0f, 3.0f};
    float floatResult = Mul(floatArr, 3);
    cout << "float数组乘积: " << floatResult << endl;

    double doubleArr[] = {0.5, 2.0, 4.0};
    double doubleResult = Mul(doubleArr, 3);
    cout << "double数组乘积: " << doubleResult << endl;

    //如果使用char数组，乘积是字符的ASCII码的乘积，例如输入a,b,c,会得到97*98*99=941094
    return 0;
}
