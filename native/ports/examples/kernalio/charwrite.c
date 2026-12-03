#include <mega65/kernal.h>
#include <stdio.h>

int main(void)
{
    byte values[128];
    for (word i = 0; i < sizeof(values); ++i)
        values[i] = (byte)i;
    byte error = m65_kernal_write_file(8, 2, "@0:CHARS,P,W", values, sizeof(values));
    if (error)
        printf("WRITE ERROR %u\n", error);
    else
        puts("CHARS WRITTEN");
    return error;
}
