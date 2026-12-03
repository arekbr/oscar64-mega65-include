#include <mega65/vic4.h>
#include <mega65/io.h>
#include <stdlib.h>
#include <stdio.h>

#pragma stacksize(256)
#pragma region(main, 0x2080, 0xd000, , , {code, data, bss, heap, stack})

int main(void)
{
	io_select_mega65();
	byte old_banking = vic4.ctrl_a;
	vic4.ctrl_a &= ~VIC3_CTRLA_ROMC;
	volatile char *memory = malloc(40000u);
	bool valid = memory != 0;
	if (valid)
	{
		for (word i = 0; i < 40000u; ++i)
			memory[i] = (char)i;
		for (word i = 0; i < 40000u && valid; ++i)
			valid = memory[i] == (char)i;
	}
	vic4.ctrl_a = old_banking;
	if (valid)
		puts("ALLOCATED 40000 BYTES AND VERIFIED");
	else
		puts("HEAP DATA ERROR");
	return valid ? 0 : 1;
}
