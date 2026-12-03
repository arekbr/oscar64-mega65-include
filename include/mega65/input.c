#include "input.h"

inline byte input_key_peek(void)
{
	return m65_input.ascii_key;
}

inline void input_key_pop(void)
{
	m65_input.ascii_key = 0;
}
