#ifndef MEGA65_KERNAL_H
#define MEGA65_KERNAL_H

#include <c64/types.h>

#define M65_KERNAL_OK            0
#define M65_KERNAL_IO_ERROR      0x80
#define M65_KERNAL_BUFFER_FULL   0x81
#define M65_KERNAL_BAD_ARGUMENT  0x82

// Native BASIC 65 SYS ABI: ROM mapped at $E000, KERNAL RAM in $0000-$1FFF,
// B=0, normal KERNAL IRQ and CPU stack active. Calls clobber A/X/Y/Z and
// arithmetic flags. Call from foreground code, with exclusive KERNAL I/O.

// Write one PETSCII byte to the current output (normally the screen).
// 0 on success, otherwise a native KERNAL error.
byte m65_kernal_put(byte petscii);

// Read a named non-empty SEQ file through KERNAL (e.g. "ASSET,S,R", device 8).
// Disk device must be in 8..30. Secondary address 2 on that device must be
// unused. name is a NUL-terminated PETSCII string in mapped bank 0. Supply
// an unused logical number 1..127 and separate destination and length storage.
// Writes *length even after an I/O error. Returns 0 on EOF, BUFFER_FULL if
// more data followed capacity, IO_ERROR for READSS errors, or a KERNAL error
// (1..9). In particular a missing SEQ may first fail on read, after OPEN.
// Closes any logical file it acquired and restores keyboard/screen channels.
// An already occupied logical file number returns error 2 without closing it.
// SETBNK/SETLFS/SETNAM workspace and last I/O status are scratch.
byte m65_kernal_read_seq(byte device, byte lfn, const char *name,
                        byte *destination, word capacity, word *length);

// Read the byte stream as stored on disk, including any PRG load address.
// The same buffer, channel and error rules apply as for m65_kernal_read_seq.
byte m65_kernal_read_file(byte device, byte lfn, const char *name,
                         byte *destination, word capacity, word *length);

// Read a raw BASIC-format "$" directory, starting with its load address.
// Reserve secondary address 0 instead of 2 on the selected disk.
byte m65_kernal_read_directory(byte device, byte lfn, byte *destination,
                               word capacity, word *length);

// Write bytes as supplied, using the disk's filename syntax, e.g.
// "@0:ASSET,S,W" to replace a SEQ file. Reserve secondary address 2 and
// an unused logical number. Closes the file and restores default I/O.
byte m65_kernal_write_file(byte device, byte lfn, const char *name,
                          const byte *source, word length);

#pragma compile("kernal.c")

#endif
