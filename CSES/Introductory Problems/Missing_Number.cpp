/*
You are given all numbers between 1,2,\ldots,n except one. 
Your task is to find the missing number.
*/

#include<bits/stdc++.h>

using namespace std;

int main(){

    long long n;

    cin >> n;

    long long arr[n];

    long long N = 0;

    for (int i = 0; i < n - 1; i++)
    {
        cin >> arr[i];
        N += arr[i];
    }
    
    long long S = (n * (n + 1)) / 2 ;

    long long a = S - N;

    cout << a;

    return 0;
}