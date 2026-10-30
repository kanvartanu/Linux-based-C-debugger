// Test fixture for the step / skip-counter interaction.  A breakpoint goes
// on line 14 (x++).  Stepping from 14 walks 14 -> 15 -> 12 -> 14; the step
// that LEAVES line 14 executes x++ and must consume one of line 14's
// remaining skips.
// Driven by run_step_skip_test.py in this directory.

int main(void)
{
	int x = 0;
	int y = 0;

	for (int i = 0; i < 10; i++)
	{
		x++;
		y += 2;
	}

	return x + y;
}
