#include <stdio.h>

int lvl4(int v4)
{
	int r4 = v4 + 1;
	return r4;
}

int lvl3(int v3)
{
	int r3 = lvl4(v3 + 1) + 10;
	return r3;
}

int lvl2(int v2)
{
	int r2 = lvl3(v2 + 1) + 100;
	return r2;
}

int lvl1(int v1)
{
	int r1 = lvl2(v1 + 1) + 1000;
	return r1;
}

int main(void)
{
	int i = 0;
	for (int n = 0; n < 4; n++)
		i = lvl1(i);
	printf("%d\n", i);
	return 0;
}
