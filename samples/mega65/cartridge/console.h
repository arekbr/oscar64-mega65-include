#ifndef SAMPLE_CARTRIDGE_CONSOLE_H
#define SAMPLE_CARTRIDGE_CONSOLE_H

#include <mega65/cartridge.h>
#include <mega65/io.h>
#include <mega65/kernal.h>

#ifndef CART_WINDOW
#define CART_WINDOW 0x6000
#endif
#ifndef CART_BANKS
#define CART_BANKS 6
#endif

static struct M65CartridgeWindow cart_window = { CART_WINDOW, CART_BANKS, 0 };

static void cartridge_bank(byte bank)
{
	if (!m65_cartridge_select(&cart_window, bank))
	{
		m65_kernal_put(0x13);
		m65_kernal_put('!');
		for (;;) {}
	}
}

static void cartridge_text(const char *text, byte color)
{
	static const byte petscii_colors[] = {
		0x90, 0x05, 0x1c, 0x9f, 0x9c, 0x1e, 0x1f, 0x9e,
		0x81, 0x95, 0x96, 0x97, 0x98, 0x99, 0x9a, 0x9b
	};
	m65_kernal_put(petscii_colors[color & 15]);
	while (*text)
		m65_kernal_put(*text++);
}

static void cartridge_cursor(byte column, byte row)
{
	__asm {
		ldx row
		ldy column
		clc
		jsr $fff0
	}
}

#ifdef __cplusplus

template<class fn, class ...P>
__noinline void native_cart_call(P... args)
{
	byte back = cart_window.loaded;
	if (back != __bankof(fn))
		cartridge_bank(__bankof(fn));
	fn(args...);
	if (back && back != __bankof(fn))
		cartridge_bank(back);
}

template<class fn>
class NativeCartCall
{
public:
	template<class ...P>
	__forceinline void operator()(P... args) const
	{
		native_cart_call<fn, P...>(args...);
	}
};

#define EF_CALL(fn) NativeCartCall<fn##_p> fn

#endif

#endif
