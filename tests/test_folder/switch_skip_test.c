#include <stdio.h>
int main(void)
{
	int i = 0;
	for (int n = 0; n < 6; n++)
	{
		switch (n % 3)
		{
		case 0:  i += 1;   break;
		case 1:  i += 10;  break;
		default: i += 100; break;
		}
	}
	printf("%d\n", i);
	return 0;
}
