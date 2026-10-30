#include <stdio.h>
int counter = 0;
int total = 100;
int addup(int v)
{
	int sum;
	sum = total + v;
	counter++;
	return sum;
}
int main(void)
{
	int i = 0;
	while (i < 3)
	{
		total = addup(i);
		i++;
	}
	printf("%d %d\n", counter, total);
	return 0;
}
