#define CART_WINDOW 0x6000
#include "console.h"

// Shared code/data region, copied from easyflash bank 0 to ram during startup

#pragma region(main, 0x2080, 0x6000, , , {code, data, bss, heap, stack})

// Section and region for first easyflash bank

#pragma section( bcode1, 0 )
#pragma section( bdata1, 0 )
#pragma overlay(cart1, 1)
#pragma region(bank1, 0x6000, 0x7000, , 1, {bcode1, bdata1 })

// Section and region for second easyflash bank

#pragma section( bcode2, 0 )
#pragma section( bdata2, 0 )
#pragma overlay(cart2, 2)
#pragma region(bank2, 0x6000, 0x7000, , 2, {bcode2, bdata2 })

#pragma section( bcode3, 0 )
#pragma section( bdata3, 0 )
#pragma overlay(cart3, 3)
#pragma region(bank3, 0x6000, 0x7000, , 3, {bcode3, bdata3 })

#pragma section( bcode4, 0 )
#pragma section( bdata4, 0 )
#pragma overlay(cart4, 4)
#pragma region(bank4, 0x6000, 0x7000, , 4, {bcode4, bdata4 })

#pragma section( bcode5, 0 )
#pragma section( bdata5, 0 )
#pragma overlay(cart5, 5)
#pragma region(bank5, 0x6000, 0x7000, , 5, {bcode5, bdata5 })

#pragma section( bcode6, 0 )
#pragma section( bdata6, 0 )
#pragma overlay(cart6, 6)
#pragma region(bank6, 0x6000, 0x7000, , 6, {bcode6, bdata6 })

// Charwin in shared memory section


// Now switch code generation to bank 1

#pragma code ( bcode1 )
#pragma data ( bdata1 )

// Print into shared charwin

__noinline void print1(void)
{
	cartridge_text(p"This is first bank", 7);
	m65_kernal_put(13);
}

// Now switch code generation to bank 2

#pragma code ( bcode2 )
#pragma data ( bdata2 )

__noinline void print2(void)
{
	cartridge_text(p"This is second bank", 7);
	m65_kernal_put(13);
}

#pragma code ( bcode3 )
#pragma data ( bdata3 )

__noinline void print3(void)
{
	cartridge_text(p"This is third bank", 7);
	m65_kernal_put(13);
}

#pragma code ( bcode4 )
#pragma data ( bdata4 )

__noinline void print4(void)
{
	cartridge_text(p"This is fourth bank", 7);
	m65_kernal_put(13);
}

#pragma code ( bcode5 )
#pragma data ( bdata5 )

__noinline void print5(void)
{
	cartridge_text(p"This is fifth bank", 7);
	m65_kernal_put(13);
}

#pragma code ( bcode6 )
#pragma data ( bdata6 )

__noinline void print6(void)
{
	cartridge_text(p"This is sixth bank", 7);
	m65_kernal_put(13);
}

// Switching code generation back to shared section

#pragma code ( code )
#pragma data ( data )


// Function for indirect cross bank call
void fcall(char bank, void (* func)())
{
	cartridge_bank(bank);
	func();
}

// Macro for indirect cross bank call
#define FCALL(f) fcall(__bankof(f), f)

int main(void)
{
	// Enable ROM

	// Init CIAs (no kernal rom was executed so far)

	// Init VIC

	// Prepare output window

	io_select_mega65();
	m65_kernal_put(147);

	// Switch easyflash ROM region to bank 1
	cartridge_bank(1);

	// Call function in bank 1
	print1();

	// Switch easyflash ROM region to bank 2
	cartridge_bank(2);

	// Call function in bank 2
	print2();

	cartridge_bank(3);
	print3();

	// Get bank of function using __bankof operator
	cartridge_bank(__bankof print4);
	print4();

	// Indirect call
	fcall(__bankof print5, print5);

	// Macro call
	FCALL(print6);

	// Loop forever
	*(volatile byte *)0x1600 = 0x5a;
	while (true)
		;

	return 0;
}
