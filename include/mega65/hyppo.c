#include "hyppo.h"

#define HDOS_OPEN_DIR    0x12
#define HDOS_READ_DIR    0x14
#define HDOS_CLOSE_DIR   0x16
#define HDOS_OPEN_FILE   0x18
#define HDOS_READ_FILE   0x1a
#define HDOS_CLOSE_FILE  0x20
#define HDOS_SET_NAME    0x2e
#define HDOS_FIND_FILE   0x34

#define SD_STATUS        (*(volatile byte *)0xd680)
#define SD_BUFFER_SELECT (*(volatile byte *)0xd689)
#define SD_WINDOW        ((volatile byte *)0xde00)
#define SD_HANDSHAKE     0x04
#define SD_MAPPED        0x08
#define SD_FDC_SWAP      0x20
#define SD_SELECT        0x80
#define SD_MAP_WINDOW    0x81
#define SD_UNMAP_WINDOW  0x82
#define SD_SECTOR_BYTES  512

// Preserve the raw A, X, Y and C in successive little-endian bytes.
// CLV occupies the byte that the processor can skip on trap return.
static unsigned long trap(byte service, byte arg_x, byte arg_y)
{
    return __asm volatile {
        lda service
        ldx arg_x
        ldy arg_y
        sta $d640
        clv
        sta accu
        stx accu + 1
        sty accu + 2
        lda #0
        rol
        sta accu + 3
    };
}

static word status(unsigned long reply)
{
    if (reply >> 24)
        return M65_HYPPO_OK;
    return (byte)reply ? (byte)reply : M65_HYPPO_BAD_REPLY;
}

static bool valid_page(const void *area)
{
    word page = (word)area;
    return !(byte)page && page >= 0x0200 && page <= 0x7e00;
}

word m65_hyppo_dir_open(byte *descriptor)
{
    if (!descriptor)
        return M65_HYPPO_BAD_BUFFER;
    unsigned long reply = trap(HDOS_OPEN_DIR, 0, 0);
    word result = status(reply);
    if (!result)
        *descriptor = (byte)reply;
    return result;
}

word m65_hyppo_dir_next(byte descriptor, struct M65HyppoDirent *entry)
{
    if (!valid_page(entry))
        return M65_HYPPO_BAD_PAGE;
    return status(trap(HDOS_READ_DIR, descriptor, (word)entry >> 8));
}

word m65_hyppo_dir_close(byte descriptor)
{
    return status(trap(HDOS_CLOSE_DIR, descriptor, 0));
}

static bool copy_sector(byte *dst, word count)
{
    bool was_mapped = (SD_STATUS & SD_MAPPED) != 0;
    byte previous_control = SD_BUFFER_SELECT & (SD_HANDSHAKE | SD_FDC_SWAP | SD_SELECT);

    if (!(previous_control & SD_SELECT))
        SD_BUFFER_SELECT = previous_control | SD_SELECT;
    if (!was_mapped)
        SD_STATUS = SD_MAP_WINDOW;

    bool mapped = (SD_STATUS & SD_MAPPED) != 0;
    if (mapped)
        for (word i = 0; i < count; ++i)
            dst[i] = SD_WINDOW[i];

    if (!was_mapped && mapped)
        SD_STATUS = SD_UNMAP_WINDOW;
    if (!(previous_control & SD_SELECT))
        SD_BUFFER_SELECT = previous_control;
    return mapped;
}

word m65_hyppo_read_file(const byte *name, byte *dst, word capacity, word *copied)
{
    if (!copied)
        return M65_HYPPO_BAD_BUFFER;
    *copied = 0;
    if (!dst && capacity)
        return M65_HYPPO_BAD_BUFFER;
    if (!valid_page(name))
        return M65_HYPPO_BAD_PAGE;
    byte length = 0;
    while (length < 64 && name[length])
        ++length;
    if (length == 64)
        return M65_HYPPO_NAME_TOO_LONG;

    word error = status(trap(HDOS_SET_NAME, 0, (word)name >> 8));
    if (error)
        return error;
    error = status(trap(HDOS_FIND_FILE, 0, 0));
    if (error)
        return error;

    unsigned long opened = trap(HDOS_OPEN_FILE, 0, 0);
    error = status(opened);
    if (error)
        return error;

    for (;;) {
        unsigned long reply = trap(HDOS_READ_FILE, 0, 0);
        word count = (word)(reply >> 8);
        // The guide specifies C=1, A=$FF, X:Y=0 at EOF. Hyppo aaf4542
        // also returns EOF as C=0, A=X=Y=0 in this particular service.
        if (!count && ((reply >> 24) || !(byte)reply))
            break;
        error = status(reply);
        if (error)
            break;
        if (count > SD_SECTOR_BYTES) {
            error = M65_HYPPO_BAD_REPLY;
            break;
        }
        if (count > capacity) {
            error = M65_HYPPO_CAPACITY;
            break;
        }
        if (!copy_sector(dst, count)) {
            error = M65_HYPPO_SECTOR_MAPPING;
            break;
        }
        dst += count;
        capacity -= count;
        *copied += count;
    }

    word closed = status(trap(HDOS_CLOSE_FILE, (byte)opened, 0));
    return error ? error : closed;
}
