#include "charset_view.h"

#pragma section(font_high, 0)
#pragma region(font, 0xc800, 0xd000, , , {font_high})

#pragma data(font_high)
const byte charset[CHARSET_SIZE] = {
    #embed "charset.bin"
};
#pragma data(data)

int main(void)
{
    return show_charset((word)charset, 0xc000, false);
}
