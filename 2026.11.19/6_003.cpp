#include <iostream>
using namespace std;
const double PI = 3.14159265358979;
class SimpleCircle {
    int *itsRadius;
public:
    SimpleCircle(int r = 0) : itsRadius(new int(r)) {}
    SimpleCircle(const SimpleCircle &c) : itsRadius(new int(*c.itsRadius)) {}
    SimpleCircle &operator=(const SimpleCircle &c) {
        if (this != &c) *itsRadius = *c.itsRadius;
        return *this;
    }
    ~SimpleCircle() { delete itsRadius; }
    void setRadius(int r) { *itsRadius = r; }
    int getRadius() const { return *itsRadius; }
    double getArea() const { return PI * *itsRadius * *itsRadius; }
    void show() const { cout << *itsRadius << " " << getArea() << endl; }
};
int main() {
    SimpleCircle c1(5);
    SimpleCircle c2 = c1;
    c1.show();
    c2.setRadius(3);
    c2.show();
    c1 = c2;
    c1.show();
    return 0;
}
