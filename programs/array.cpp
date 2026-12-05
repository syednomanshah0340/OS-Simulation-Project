
#include <iostream>
using namespace std;

int main()
{
    const int SIZE = 1000000;
    static int arr[SIZE];

    for (int i = 0; i < SIZE; i++)
        arr[i] = i * 2;

    long long sum = 0;

    for (int i = 0; i < SIZE; i++)
        sum += arr[i];

    cout << "Array Processing Completed!" << endl;
    cout << "Total: " << sum << endl;

    return 0;
}
