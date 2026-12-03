#include <mega65/kernal.h>
#include <stdio.h>

static byte values[128];

int main(void)
{
    word length;
    byte error = m65_kernal_read_file(8, 2, "CHARS,P,R", values, sizeof(values), &length);
    if (error)
        printf("READ ERROR %u\n", error);
    else
    {
        m65_kernal_put(147);
        for (word i = 0; i < length; ++i)
        {
            printf("%u:%u ", i, values[i]);
            if ((i & 7) == 7)
                putchar('\n');
        }
        putchar('\n');
    }
    return error;
}
