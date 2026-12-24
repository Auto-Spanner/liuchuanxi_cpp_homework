#include <iostream>
using namespace std;
const double PI = 3.14159265358979;
class Shape {
public:
    virtual double getArea() const = 0;
    virtual ~Shape() {}
};
class Rectangle : public Shape {
    double w, h;
public:
    Rectangle(double w = 0, double h = 0) : w(w), h(h) {}
    double getArea() const override { return w * h; }
};
class Circle : public Shape {
    double r;
public:
    Circle(double r = 0) : r(r) {}
    double getArea() const override { return PI * r * r; }
};
class Square : public Rectangle {
public:
    Square(double s = 0) : Rectangle(s, s) {}
};
int main() {
    Shape *s1 = new Rectangle(3, 4);
    Shape *s2 = new Circle(2);
    Shape *s3 = new Square(5);
    cout << s1->getArea() << " " << s2->getArea() << " " << s3->getArea() << endl;
    delete s1;
    delete s2;
    delete s3;
    return 0;
}
