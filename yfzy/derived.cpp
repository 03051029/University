#include <iostream>

//基类
class Base1 {
public:
    int a;
    Base1(int a = 0) : a(a) {
        std::cout << "构造 Base1 (a=" << a << ")\n";
    }
    ~Base1() {
        std::cout << "析构 Base1\n";
    }
};

//基类2
class Base2 {
public:
    int b;
    Base2(int b = 0) : b(b) {
        std::cout << "构造 Base2 (b=" << b << ")\n";
    }
    ~Base2() {
        std::cout << "析构 Base2\n";
    }
};

//派生类
class Derived : public Base1, public Base2 {
public:
    int c;
    Derived(int a, int b, int c) : Base1(a), Base2(b), c(c) {
        std::cout << "构造 Derived (c=" << c << ")\n";
    }
    ~Derived() {
        std::cout << "析构 Derived\n";
    }
};

int main() {
    Derived obj(10, 20, 30);
    std::cout << "\n问题答案：\n构造的调用顺序：Base1 Base2 Derived\n因为构造函数的调用顺序按照声明顺序，因为声明顺序为先继承Base1，再继承Base2，所以构造时先调用Base1，再调用Base2，最后调用自身\n析构的调用顺序：Derived Base2 Base1\n因为后构造的先析构，所以自身现被析构，再逆序析构\n题1中调用顺序是：GameObject  PhysicalObject  VisualObject  Ball\n其中GameObject被调用两次，是被PhysicalObject和VisualObject调用\n析构顺序：Ball  VisualObject  PhysicalObject  GameObject\n" << std::endl;
    return 0;
}
