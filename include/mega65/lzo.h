#ifndef MEGA65_LZO_H
#define MEGA65_LZO_H

#include <c64/types.h>

// Validate one Oscar64 LZO stream, then expand exactly output_size bytes
// using the upstream decoder. The source and destination must be disjoint.
// Returns the bytes consumed, including the terminator, or zero on failure.
word m65_lzo_expand(const byte *source, word source_size,
                    byte *destination, word output_size);

// Expand a nonempty stream of up to capacity bytes with unknown output size.
// Reports the expanded size on success and zero on failure.
word m65_lzo_expand_bounded(const byte *source, word source_size,
                            byte *destination, word capacity, word *output_size);

#pragma compile("lzo.c")

#endif
