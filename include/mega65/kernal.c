#include "kernal.h"

#define SERIAL_EOF 0x40
#define CALL_FAILED 0xff
#define FILE_ALREADY_OPEN 2

byte m65_kernal_put(byte petscii)
{
    return (byte)__asm {
        lda petscii
        jsr $ffd2
        bcs .error
        lda #0
    .error:
        sta accu
    };
}

static byte open_file(byte device, byte lfn, byte secondary, const char *name, byte size)
{
    return (byte)__asm {
        lda #0
        tax
        jsr $ff6b
        lda lfn
        ldx device
        ldy secondary
        jsr $ffba
        lda size
        ldx name
        ldy name + 1
        jsr $ffbd
        jsr $ffc0
        bcs .error
        lda #0
    .error:
        sta accu
    };
}

static bool lfn_used(byte lfn)
{
    return (byte)__asm {
        lda lfn
        jsr $ff5f
        lda #0
        bcs .done
        lda #1
    .done:
        sta accu
    };
}

static byte select_input(byte lfn)
{
    return (byte)__asm {
        ldx lfn
        jsr $ffc6
        bcs .error
        lda #0
    .error:
        sta accu
    };
}

static byte select_output(byte lfn)
{
    return (byte)__asm {
        ldx lfn
        jsr $ffc9
        bcs .error
        lda #0
    .error:
        sta accu
    };
}

static byte serial_status(void)
{
    return (byte)__asm {
        jsr $ffb7
        sta accu
    };
}

static word read_input(void)
{
    return __asm {
        jsr $ffcf
        bcs .error
        pha
        jsr $ffb7
        tax
        pla
        jmp .result
    .error:
        ldx #$ff
    .result:
        sta accu
        stx accu + 1
    };
}

static byte close_file(byte lfn)
{
    return (byte)__asm {
        jsr $ffcc
        lda lfn
        clc
        jsr $ffc3
        bcs .error
        lda #0
    .error:
        sta accu
    };
}

static byte prepare_file(byte device, byte lfn, byte secondary, const char *name)
{
    if (device < 8 || device > 30 || !name || !name[0] || !lfn || lfn > 127)
        return M65_KERNAL_BAD_ARGUMENT;

    word size = 0;
    while (size < 255 && name[size])
        ++size;
    if (name[size])
        return M65_KERNAL_BAD_ARGUMENT;

    if (lfn_used(lfn))
        return FILE_ALREADY_OPEN;

    byte error = open_file(device, lfn, secondary, name, (byte)size);
    // A failed OPEN can still have inserted a logical file table entry.
    if (error && lfn_used(lfn))
        close_file(lfn);
    return error;
}

static byte read_file(byte device, byte lfn, byte secondary, const char *name,
                      byte *destination, word capacity, word *length)
{
    if (!length)
        return M65_KERNAL_BAD_ARGUMENT;
    *length = 0;
    if (!destination && capacity)
        return M65_KERNAL_BAD_ARGUMENT;

    byte error = prepare_file(device, lfn, secondary, name);
    if (error)
        return error;

    error = select_input(lfn);
    while (!error)
    {
        word input = read_input();
        byte status = (byte)(input >> 8);
        if (status == CALL_FAILED)
            error = (byte)input ? (byte)input : M65_KERNAL_IO_ERROR;
        else if (status & ~SERIAL_EOF)
            error = M65_KERNAL_IO_ERROR;
        else if (*length == capacity)
            error = M65_KERNAL_BUFFER_FULL;
        else
        {
            destination[(*length)++] = (byte)input;
            if (status & SERIAL_EOF)
                break;
        }
    }

    byte close_error = close_file(lfn);
    return error ? error : close_error;
}

byte m65_kernal_read_file(byte device, byte lfn, const char *name,
                          byte *destination, word capacity, word *length)
{
    return read_file(device, lfn, 2, name, destination, capacity, length);
}

byte m65_kernal_read_seq(byte device, byte lfn, const char *name,
                        byte *destination, word capacity, word *length)
{
    return m65_kernal_read_file(device, lfn, name, destination, capacity, length);
}

byte m65_kernal_read_directory(byte device, byte lfn, byte *destination,
                               word capacity, word *length)
{
    return read_file(device, lfn, 0, "$", destination, capacity, length);
}

// Oscar64 156307c can crash when it inlines this byte loop into the caller.
__noinline byte m65_kernal_write_file(byte device, byte lfn, const char *name,
                           const byte *source, word length)
{
    if (!source && length)
        return M65_KERNAL_BAD_ARGUMENT;
    byte error = prepare_file(device, lfn, 2, name);
    if (error)
        return error;

    error = select_output(lfn);
    while (!error && length)
    {
        error = m65_kernal_put(*source++);
        if (!error && serial_status())
            error = M65_KERNAL_IO_ERROR;
        --length;
    }

    byte close_error = close_file(lfn);
    if (error)
        return error;
    if (close_error)
        return close_error;
    return serial_status() ? M65_KERNAL_IO_ERROR : M65_KERNAL_OK;
}
