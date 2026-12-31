/*
Consider an algorithm that takes as input a positive integer n. 
If n is even, the algorithm divides it by two, and if n is odd, the algorithm multiplies it by three and adds one. 
The algorithm repeats this, until n is one.
*/

#include <bits/stdc++.h>
using namespace std;

int main() {
    long long  n;
    cin >> n;

    long long   i = n;
    cout << i; 

    while (i != 1) {
        if (i % 2 == 0) {
            i = i / 2;
        } else {
            i = i * 3 + 1;
        }
        cout << " " << i; 
    }

    return 0;
}

