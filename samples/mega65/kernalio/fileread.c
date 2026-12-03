#include <mega65/kernal.h>
#include <stdio.h>

struct Score
{
    char name[5];
    word points;
};

static struct Score scores[4];

int main(void)
{
    word length;
    byte error = m65_kernal_read_file(8, 2, "HIGHSCORE,P,R",
                                      (byte *)scores, sizeof(scores), &length);
    if (error || length != sizeof(scores))
    {
        printf("READ ERROR %u, %u BYTES\n", error, length);
        return 1;
    }

    for (byte i = 0; i < 4; ++i)
        printf("%.4s : %u\n", scores[i].name, scores[i].points);
    return 0;
}
