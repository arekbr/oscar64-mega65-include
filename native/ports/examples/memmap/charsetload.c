#include <mega65/kernal.h>
#include <mega65/lzo.h>
#include "charset_view.h"

static byte packed[2080];
static byte charset[CHARSET_SIZE];

int main(void)
{
    word size;
    if (m65_kernal_read_file(8, 2, "CHARSET,P,R", packed, sizeof(packed), &size)
        || m65_lzo_expand(packed, size, charset, sizeof(charset)) != size
        || !dma_memory_copy(0xc000, (word)charset, sizeof(charset)))
    {
        puts("CHARSET LOAD ERROR");
        return 1;
    }
    return show_charset(0xc000, 0xcc00, false);
}
