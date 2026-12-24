#include <iostream>
#include <string>
using namespace std;
int countLetters(const string &s) {
    int n = 0;
    for (char c : s)
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z')) ++n;
    return n;
}
int main() {
    string s;
    getline(cin, s);
    cout << countLetters(s) << endl;
    return 0;
}
