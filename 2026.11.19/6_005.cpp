#include <iostream>
#include <string>
using namespace std;
void rev(string &s, int l, int r) {
    if (l >= r) return;
    char t = s[l]; s[l] = s[r]; s[r] = t;
    rev(s, l + 1, r - 1);
}
void reverse(string &s) {
    if (!s.empty()) rev(s, 0, (int)s.size() - 1);
}
int main() {
    string s;
    getline(cin, s);
    reverse(s);
    cout << s << endl;
    return 0;
}
