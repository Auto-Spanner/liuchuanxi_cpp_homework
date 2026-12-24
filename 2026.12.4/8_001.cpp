#include <iostream>
using namespace std;
const double PI = 3.14159265358979;
class Shape {
public:
    virtual double getArea() const = 0;
    virtual double getPerim() const = 0;
    virtual ~Shape() {}
};
class Rectangle : public Shape {
    double w, h;
public:
    Rectangle(double w = 0, double h = 0) : w(w), h(h) {}
    double getArea() const override { return w * h; }
    double getPerim() const override { return 2 * (w + h); }
};
class Circle : public Shape {
    double r;
public:
    Circle(double r = 0) : r(r) {}
    double getArea() const override { return PI * r * r; }
    double getPerim() const override { return 2 * PI * r; }
};
int main() {
    Shape *s1 = new Rectangle(3, 4);
    Shape *s2 = new Circle(2);
    cout << s1->getArea() << " " << s1->getPerim() << endl;
    cout << s2->getArea() << " " << s2->getPerim() << endl;
    delete s1;
    delete s2;
    return 0;
}
