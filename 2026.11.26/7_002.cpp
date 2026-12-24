#include <iostream>
using namespace std;
class BaseClass {
public:
    void fn1() { cout << "BaseClass::fn1" << endl; }
    void fn2() { cout << "BaseClass::fn2" << endl; }
};
class DerivedClass : public BaseClass {
public:
    void fn1() { cout << "DerivedClass::fn1" << endl; }
    void fn2() { cout << "DerivedClass::fn2" << endl; }
};
int main() {
    DerivedClass d;
    DerivedClass *pd = &d;
    BaseClass *pb = &d;
    d.fn1(); d.fn2();
    pd->fn1(); pd->fn2();
    pb->fn1(); pb->fn2();
    return 0;
}
