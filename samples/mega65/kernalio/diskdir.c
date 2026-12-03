#include <mega65/kernal.h>
#include <stdio.h>

static byte directory[8192];

int main(void)
{
    word length;
    byte error = m65_kernal_read_directory(8, 2, directory, sizeof(directory), &length);
    if (error)
    {
        printf("DIRECTORY ERROR %u\n", error);
        return error;
    }

    word offset = 2; // The first two bytes are the BASIC load address.
    while (offset + 2 <= length)
    {
        if (!(directory[offset] | directory[offset + 1]))
            return 0;
        if (offset + 4 >= length)
            break;
        word blocks = directory[offset + 2] | ((word)directory[offset + 3] << 8);
        printf("%u ", blocks);
        offset += 4;
        while (offset < length && directory[offset])
            m65_kernal_put(directory[offset++]);
        m65_kernal_put(13);
        ++offset;
    }
    puts("DIRECTORY TRUNCATED");
    return 1;
}
