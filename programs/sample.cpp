
#include <iostream>
using namespace std;

int main()
{
    long long sum = 0;

    for (long long i = 0; i < 50000000; i++)
    {
        sum += i;
    }

    cout << "Program completed: " << sum << endl;

    return 0;
}

