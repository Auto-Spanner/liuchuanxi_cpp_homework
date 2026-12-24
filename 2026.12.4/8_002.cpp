#include <iostream>
using namespace std;
class Point {
    int x, y;
public:
    Point(int x = 0, int y = 0) : x(x), y(y) {}
    Point &operator++() { ++x; ++y; return *this; }
    Point operator++(int) { Point t = *this; ++x; ++y; return t; }
    Point &operator--() { --x; --y; return *this; }
    Point operator--(int) { Point t = *this; --x; --y; return t; }
    void show() const { cout << x << " " << y << endl; }
};
int main() {
    Point p(1, 2);
    Point a = p++;
    a.show();
    p.show();
    Point b = ++p;
    b.show();
    p.show();
    Point c = p--;
    c.show();
    p.show();
    Point d = --p;
    d.show();
    p.show();
    return 0;
}
