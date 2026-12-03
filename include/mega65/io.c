#include "io.h"

inline void io_select_mega65(void)
{
	io_key = IO_KEY_MEGA65_1;
	io_key = IO_KEY_MEGA65_2;
}

inline void io_select_c65(void)
{
	io_key = IO_KEY_C65_1;
	io_key = IO_KEY_C65_2;
}

inline void io_select_c64(void)
{
	io_key = IO_KEY_C64;
	io_key = IO_KEY_C64;
}
