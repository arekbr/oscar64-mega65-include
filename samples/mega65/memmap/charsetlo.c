#include "charset_view.h"

#pragma region(main, 0x2080, 0x5000, , , {code, data, bss, heap, stack})
#pragma section(font_low, 0)
#pragma region(font, 0x5000, 0x5800, , , {font_low})

#pragma data(font_low)
const byte charset[CHARSET_SIZE] = {
    #embed "charset.bin"
};
#pragma data(data)

int main(void)
{
    return show_charset((word)charset, 0x6000, true);
}
