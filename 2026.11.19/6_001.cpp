#include <iostream>
using namespace std;
int main() {
    int a;
    int *p = &a;
    *p = 9;
    cout << "the value at p: " << *p << endl;
    return 0;
}
