#include <iostream>
using namespace std;
class Cat {
    static int numOfCats;
public:
    Cat() { ++numOfCats; }
    Cat(const Cat &) { ++numOfCats; }
    ~Cat() { --numOfCats; }
    static int getNumOfCats() { return numOfCats; }
};
int Cat::numOfCats = 0;
int main() {
    Cat a, b;
    cout << Cat::getNumOfCats() << endl;
    { Cat c; cout << Cat::getNumOfCats() << endl; }
    cout << Cat::getNumOfCats() << endl;
    return 0;
}
