#define CART_WINDOW 0x7000
#include "console.h"
#include <string.h>

// Shared code/data region, copied from easyflash bank 0 to ram during startup

#pragma region(main, 0x2080, 0x6000, , , {code, data, bss, heap, stack})

// Section and region for first easyflash bank, code is compiled for a
// target address of 0x7000 but placed into the bank at 0x8000
// The data section is first to ensure the jump table is at the start
// address

#pragma section( bcode1, 0 )
#pragma section( bdata1, 0 )
#pragma overlay(cart1, 1)
#pragma region(bank1, 0x7000, 0x8000, , 1, {bdata1, bcode1  })

// Section and region for second easyflash bank

#pragma section( bcode2, 0 )
#pragma section( bdata2, 0 )
#pragma overlay(cart2, 2)
#pragma region(bank2, 0x7000, 0x8000, , 2, {bdata2, bcode2  })

#pragma section( bcode3, 0 )
#pragma section( bdata3, 0 )
#pragma overlay(cart3, 3)
#pragma region(bank3, 0x7000, 0x8000, , 3, {bdata3, bcode3  })

#pragma section( bcode4, 0 )
#pragma section( bdata4, 0 )
#pragma overlay(cart4, 4)
#pragma region(bank4, 0x7000, 0x8000, , 4, {bdata4, bcode4  })

#pragma section( bcode5, 0 )
#pragma section( bdata5, 0 )
#pragma overlay(cart5, 5)
#pragma region(bank5, 0x7000, 0x8000, , 5, {bdata5, bcode5  })

#pragma section( bcode6, 0 )
#pragma section( bdata6, 0 )
#pragma overlay(cart6, 6)
#pragma region(bank6, 0x7000, 0x8000, , 6, {bdata6, bcode6  })

// Charwin in shared memory section


struct EntryTable
{
	void (*fhello)(void);
	void (*fdone)(void);
};	

// Now switch code generation to bank 1

#pragma code ( bcode1 )
#pragma data ( bdata1 )

// Print into shared charwin

__noinline void print1(void)
{
	cartridge_text(p"This is first bank", 7);
}

void done1(void)
{
	m65_kernal_put(13);
}

const EntryTable	entry1 = {
	.fhello = &print1,
	.fdone = &done1
};

// make sure the function is referenced
#pragma reference(entry1)

// Now switch code generation to bank 2

#pragma code ( bcode2 )
#pragma data ( bdata2 )

__noinline void print2(void)
{
	cartridge_text(p"This is second bank", 7);
}

void done2(void)
{
	m65_kernal_put(13);
}

const EntryTable	entry2 = {
	.fhello = &print2,
	.fdone = &done2
};

// make sure the function is referenced
#pragma reference(entry2)

#pragma code ( bcode3 )
#pragma data ( bdata3 )

__noinline void print3(void)
{
	cartridge_text(p"This is third bank", 7);
}

void done3(void)
{
	m65_kernal_put(13);
}

const EntryTable	entry3 = {
	.fhello = &print3,
	.fdone = &done3
};

#pragma reference(entry3)

#pragma code ( bcode4 )
#pragma data ( bdata4 )

__noinline void print4(void)
{
	cartridge_text(p"This is fourth bank", 7);
}

void done4(void)
{
	m65_kernal_put(13);
}

const EntryTable	entry4 = {
	.fhello = &print4,
	.fdone = &done4
};

#pragma reference(entry4)

#pragma code ( bcode5 )
#pragma data ( bdata5 )

__noinline void print5(void)
{
	cartridge_text(p"This is fifth bank", 7);
}

void done5(void)
{
	m65_kernal_put(13);
}

const EntryTable	entry5 = {
	.fhello = &print5,
	.fdone = &done5
};

#pragma reference(entry5)

#pragma code ( bcode6 )
#pragma data ( bdata6 )

__noinline void print6(void)
{
	cartridge_text(p"This is sixth bank", 7);
}

void done6(void)
{
	m65_kernal_put(13);
}

const EntryTable	entry6 = {
	.fhello = &print6,
	.fdone = &done6
};

#pragma reference(entry6)

// Switching code generation back to shared section

#pragma code ( code )
#pragma data ( data )

// Copy the data of the rom bank, and call the function
// with the jump table

void callbank(char bank)
{
	cartridge_bank(bank);

	// call function at start of copied section
	((EntryTable *)0x7000)->fhello();
	((EntryTable *)0x7000)->fdone();
}

int main(void)
{
	// Enable ROM

	// Init CIAs (no kernal rom was executed so far)

	// Init VIC

	// Prepare output window

	io_select_mega65();
	m65_kernal_put(147);


	// Call function in bank 1
	callbank(1);
	
	// Switch easyflash ROM region to bank 2
	callbank(2);

	callbank(3);
	callbank(4);
	callbank(5);
	callbank(6);

	// Loop forever
	*(volatile byte *)0x1600 = 0x5a;
	while (true)
		;

	return 0;
}
