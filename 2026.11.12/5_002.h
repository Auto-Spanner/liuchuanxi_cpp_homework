#ifndef FRIEND_H
#define FRIEND_H
class X;
class Y {
public:
    void g(X *p);
};
class X {
    int i;
public:
    X() : i(0) {}
    void show() const;
    friend void Y::g(X *p);
    friend class Z;
    friend void h(X *p);
};
class Z {
public:
    void f(X *p);
};
void h(X *p);
#endif
