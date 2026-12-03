#include <mega65/kernal.h>

static void print_petscii(const char *text)
{
    while (*text)
        m65_kernal_put(*text++);
}

int main(void)
{
    byte asset[8];
    word size;
    byte error = m65_kernal_read_seq(8, 2, "ASSET,S,R", asset, sizeof(asset), &size);
    if (error)
        print_petscii("PLEASE MOUNT THE D81 WITH ASSET\r");
    else
    {
        print_petscii("ASSET: ");
        for (word i = 0; i < size; ++i)
            m65_kernal_put(asset[i]);
        m65_kernal_put(13);
    }
    return 0;
}
