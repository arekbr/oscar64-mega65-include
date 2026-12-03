#include <mega65/kernal.h>
#include <stdio.h>

struct Score
{
    char name[5];
    word points;
};

static const struct Score scores[] = {
    {"AAA", 10000}, {"BBB", 9000}, {"CCC", 8000}, {"DDD", 4000}
};

int main(void)
{
    byte error = m65_kernal_write_file(8, 2, "@0:HIGHSCORE,P,W",
                                       (const byte *)scores, sizeof(scores));
    if (error)
        printf("WRITE ERROR %u\n", error);
    else
        puts("HIGHSCORE WRITTEN");
    return error;
}
