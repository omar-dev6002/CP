#include<bits/stdc++.h>

using namespace std;

int main(){

    string have;

    string need;

    getline(cin, have);
    getline(cin, need);

    int freq[26] = {0};

    for(char c: have){
        freq[c - 'a']++;
    }

    for(char c: need){
        freq[c - 'a']--;
    }

    int total_missing = 0;

    for (int i = 0; i < 26; i++)
    {
        if (freq[i] < 0)
        {
           total_missing += abs(freq[i]);

        }  
    }

    cout << total_missing << endl;
    
    return 0;
}