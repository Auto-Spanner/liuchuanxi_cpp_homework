#include "5_002.h"
#include <iostream>
using namespace std;
void X::show() const { cout << i << endl; }
void Y::g(X *p) { ++p->i; }
void Z::f(X *p) { p->i += 5; }
void h(X *p) { p->i += 10; }
