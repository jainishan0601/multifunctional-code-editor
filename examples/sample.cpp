#include <iostream>
#include <vector>

using namespace std;

// Sum the even numbers in a list.
int sumEven(const vector<int>& values) {
    int total = 0;
    for (int value : values) {
        if (value % 2 == 0) total += value;
    }
    return total;
}

int main() {
    vector<int> values = {1, 2, 3, 4, 5, 6};
    cout << "sum of evens: " << sumEven(values) << endl;
    return 0;
}
