#include "charset_view.h"

static const byte charset[CHARSET_SIZE] = {
    #embed "charset.bin"
};

int main(void)
{
    if (!dma_memory_copy(0xd000, (word)charset, sizeof(charset)))
        return 1;
    return show_charset(0xd000, 0xcc00, false);
}
