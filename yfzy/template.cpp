#include <iostream>
#include <string>
using namespace std;

template <class Type>
class Repository {
private:
    Type items[100];
    int size;

public:
    Repository() : size(0) {}

    // 添加元素（若未满）
    void Add(const Type& item) {
        if (size < 100) {
            items[size++] = item;
        }
    }

    Type Get(int index) const {
        return items[index];
    }

    int GetSize() const {
        return size;
    }
};

int main() {
    Repository<int> intRepo;
    intRepo.Add(10);
    intRepo.Add(20);
    intRepo.Add(30);
    cout << "int仓库元素: ";
    for (int i = 0; i < intRepo.GetSize(); ++i) {
        cout << intRepo.Get(i) << " ";
    }
    cout << endl;

    Repository<string> stringRepo;
    stringRepo.Add("Hello");
    stringRepo.Add("World");
    cout << "string仓库元素: ";
    for (int i = 0; i < stringRepo.GetSize(); ++i) {
        cout << stringRepo.Get(i) << " ";
    }
    cout << endl;

    return 0;
}
//不可以直接使用，因为类模板是类型特定的，必须实例化为具体类型才能使用
//解决方法可以使用多态或者将函数定义为模板函数来实现对不同类型的支持
//例如使用class GameObject基类指针和虚函数virtual void Display() const = 0，后使用派生类实现不同类型

     
