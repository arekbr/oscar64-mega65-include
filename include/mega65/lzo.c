#include "lzo.h"
#include <oscar.h>

static word expand(const byte *source, word source_size, byte *destination,
                   word capacity, word *output_size, bool exact)
{
    if (!source || !destination || !capacity)
        return 0;

    word consumed = 0;
    word produced = 0;
    while (consumed < source_size)
    {
        byte command = source[consumed++];
        if (!command)
        {
            if (!produced || (exact && produced != capacity))
                return 0;
            oscar_expand_lzo((char *)destination, (const char *)source);
            if (output_size)
                *output_size = produced;
            return consumed;
        }

        byte length = command & 0x7f;
        if (!length || length > capacity - produced)
            return 0;
        if (command & 0x80)
        {
            if (consumed == source_size)
                return 0;
            byte distance = source[consumed++];
            if (!distance || distance > produced)
                return 0;
        }
        else
        {
            if (length > source_size - consumed)
                return 0;
            consumed += length;
        }
        produced += length;
    }
    return 0;
}

word m65_lzo_expand(const byte *source, word source_size, byte *destination, word output_size)
{
    return expand(source, source_size, destination, output_size, 0, true);
}

word m65_lzo_expand_bounded(const byte *source, word source_size,
                            byte *destination, word capacity, word *output_size)
{
    if (!output_size)
        return 0;
    *output_size = 0;
    return expand(source, source_size, destination, capacity, output_size, false);
}
