#include <mega65/lzo.h>
#include "charset_view.h"

static const byte packed[] = {
    #embed 2048 0 lzo "charset.bin"
};
static byte charset[CHARSET_SIZE];

int main(void)
{
    if (m65_lzo_expand(packed, sizeof(packed), charset, sizeof(charset)) != sizeof(packed)
        || !dma_memory_copy(0xd000, (word)charset, sizeof(charset)))
        return 1;
    return show_charset(0xd000, 0xcc00, false);
}
