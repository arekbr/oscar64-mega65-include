#include <stdio.h>
#include <math.h>
#include "clock.h"

// Error function for reaching target vector of (1.0, 0.0) at end of
// iterations
float ferror(float x, float y)
{
	return (x - 1.0) * (x - 1.0) + y * y;
}

// Read the initial value at run time to keep the arithmetic in the benchmark.
static volatile float initial_x = 1.0;

int main(void)
{
	// Declare float variables
	float	fx = initial_x, fy = 0.0;

	static const int N = 200;

	// Float constant for step, N th of the circumference
	static const float	ds = 2.0 * PI / N;

	unsigned long start = lesson_clock();

	// Loop N interations for full circle
	for(int i=0; i<N; i++)
	{
		// Direction to move in small steps in a circle
		float dx = ds * -fy, dy = ds * fx;

		// Advance by step
		fx += dx; fy += dy;
	}

	unsigned long ticks = start - lesson_clock();

	// Print result
	printf("V: %6.3f %6.3f  E: %6.3f  T: %lu CIA TICKS\n", fx, fy, ferror(fx, fy), ticks);

	return 0;
}
