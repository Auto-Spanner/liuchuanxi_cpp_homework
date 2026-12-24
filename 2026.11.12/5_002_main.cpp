#include "5_002.h"
int main() {
    X x;
    Y y;
    Z z;
    x.show();
    y.g(&x);
    x.show();
    z.f(&x);
    x.show();
    h(&x);
    x.show();
    return 0;
}
