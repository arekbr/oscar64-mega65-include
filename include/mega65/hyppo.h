#ifndef MEGA65_HYPPO_H
#define MEGA65_HYPPO_H

#include <c64/types.h>

#define M65_HYPPO_OK              0x00
#define M65_HYPPO_BAD_PAGE        0x10
#define M65_HYPPO_NAME_TOO_LONG   0x81
#define M65_HYPPO_DIR_END         0x85
#define M65_HYPPO_NOT_FOUND       0x88
#define M65_HYPPO_BAD_DESCRIPTOR  0x89

// Library errors occupy values above the one-byte HDOS error range.
#define M65_HYPPO_CAPACITY        0x100
#define M65_HYPPO_SECTOR_MAPPING  0x101
#define M65_HYPPO_BAD_REPLY       0x102
#define M65_HYPPO_BAD_BUFFER      0x103

struct M65HyppoDirent {
    byte long_name[64];          // ASCIIZ
    byte long_name_length;
    byte short_name[11];         // Space-padded 8.3, with no dot or terminator.
    byte reserved[2];
    byte first_cluster_le[4];
    byte size_le[4];
    byte attributes;
};

// HDOS services require MEGA65 I/O and an available SD volume. Use from the
// mainline with exclusive access to HDOS state and the SD sector buffer.
// Returns zero or the one-byte HDOS error. A directory can be read until
// M65_HYPPO_DIR_END, then closed using only the descriptor returned by open.
// The 87-byte entry starts at a page boundary in identity-mapped bank 0
// RAM, $0200-$7E00. A null descriptor output is M65_HYPPO_BAD_BUFFER.
word m65_hyppo_dir_open(byte *descriptor);
word m65_hyppo_dir_next(byte descriptor, struct M65HyppoDirent *entry);
word m65_hyppo_dir_close(byte descriptor);

// Read a named file from the current FAT directory. The name is zero-
// terminated ASCII (up to 63 characters) in an identity-mapped bank-0
// page at $0200-$7E00. Destination and result word are disjoint RAM
// spans outside $DE00-$DFFF and separate from the filename. A null
// result or a null destination with nonzero capacity is BAD_BUFFER.
// On a capacity error, the file is closed and the overflowing sector is
// discarded. The result word reports the bytes already copied. On success,
// it reports the whole file size. Only this call's own descriptor is closed.
word m65_hyppo_read_file(const byte *name, byte *dst, word capacity, word *copied);

#pragma compile("hyppo.c")
#endif
