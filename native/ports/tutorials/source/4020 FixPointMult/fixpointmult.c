#include <stdio.h>
#include <math.h>
#include "clock.h"
#include <fixmath.h>

static const int FBITS = 12;
#define FCONST(x)	(int)((x) * (1 << FBITS) + 0.5)
#define FMUL(x, y) (int)((long)(x) * (long)(y) >> FBITS)
#define FFLOAT(x) ((float)(x) / (1 << FBITS))

// Error function for reaching target vector of (1.0, 0.0) at end of
// iterations
float ferror(float x, float y)
{
	return (x - 1.0) * (x - 1.0) + y * y;
}

// Read the initial value at run time to keep the arithmetic in the benchmark.
static volatile int initial_x = FCONST(1.0);

int main(void)
{
	// Declare float variables
	int	fx = initial_x, fy = FCONST(0.0);

	static const int N = 200;

	// Float constant for step, N th of the circumference
	static const int	ds = FCONST(2.0 * PI / N);

	unsigned long start = lesson_clock();

	// Loop N interations
	for(int i=0; i<N; i++)
	{
		// Direction to move in small steps in a circle
		int dx = lmul4f12s(ds, -fy), dy = lmul4f12s(ds, fx);

		// Advance by step
		fx += dx; fy += dy;
	}

	unsigned long ticks = start - lesson_clock();

	// Print result
	printf("V: %6.3f %6.3f  E: %6.3f  T: %lu CIA TICKS\n", FFLOAT(fx), FFLOAT(fy), ferror(FFLOAT(fx), FFLOAT(fy)), ticks);

	return 0;
}
