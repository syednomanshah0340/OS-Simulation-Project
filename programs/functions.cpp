
#include <iostream>
using namespace std;

int square(int n)
{
    return n * n;
}

int calculate(int n)
{
    int result = square(n);
    return result + 100;
}

int main()
{
    int answer = 0;

    for (int i = 1; i <= 1000000; i++)
        answer += calculate(i % 100);

    cout << "Function Testing Completed!" << endl;
    cout << "Result: " << answer << endl;

    return 0;
}
