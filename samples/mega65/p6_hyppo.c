#include <mega65/hyppo.h>
#include <mega65/io.h>

#define RESULT ((volatile byte *)0x1600)
#define SECTOR 512
#define FILE_SIZE 529
#define GUARD 0xa7

static struct M65HyppoDirent entry;
#pragma align(entry, 256)
static byte data[FILE_SIZE + 2];

// HDOS filenames use ASCII. The compiler's character mapping is independent.
static const byte payload_name[] = {
    0x50, 0x41, 0x59, 0x4c, 0x4f, 0x41, 0x44, 0x2e, 0x42, 0x49, 0x4e, 0
};
static const byte missing_name[] = {
    0x4d, 0x49, 0x53, 0x53, 0x49, 0x4e, 0x47, 0x2e, 0x42, 0x49, 0x4e, 0
};
static const byte full_sector_name[] = {
    0x46, 0x55, 0x4c, 0x4c, 0x2e, 0x42, 0x49, 0x4e, 0
};

static void set_name(const byte *ascii)
{
    byte i = 0;
    do {
        entry.long_name[i] = ascii[i];
    } while (ascii[i++]);
}

static bool found_fixture(void)
{
    for (byte i = 0; i < sizeof(payload_name); ++i)
        if (entry.long_name[i] != payload_name[i])
            return false;
    return entry.size_le[0] == (byte)FILE_SIZE &&
           entry.size_le[1] == (FILE_SIZE >> 8) &&
           !entry.size_le[2] && !entry.size_le[3] && !(entry.attributes & 0x10);
}

static void fill_guard(void)
{
    for (word i = 0; i < sizeof(data); ++i)
        data[i] = GUARD;
}

static bool data_matches(word copied)
{
    if (data[0] != GUARD || copied > FILE_SIZE)
        return false;
    for (word i = 0; i < copied; ++i) {
        byte expected = 0x55 + (byte)i * 37 + (byte)(i >> 8) * 19;
        if (data[1 + i] != expected)
            return false;
    }
    for (word i = 1 + copied; i < sizeof(data); ++i)
        if (data[i] != GUARD)
            return false;
    return true;
}

int main(void)
{
    byte fd, held, checks = 0, recovery = 0;
    word result, copied;
    io_select_mega65();

    result = m65_hyppo_dir_open(&fd);
    RESULT[3] = (byte)result;
    if (!result) {
        if (m65_hyppo_dir_next(fd, (struct M65HyppoDirent *)(entry.long_name + 1)) ==
                M65_HYPPO_BAD_PAGE &&
            m65_hyppo_dir_next(fd, (struct M65HyppoDirent *)0x7f00) ==
                M65_HYPPO_BAD_PAGE)
            checks |= 0x01;
        for (byte i = 0; i < 64; ++i) {
            result = m65_hyppo_dir_next(fd, &entry);
            if (result)
                break;
            if (found_fixture())
                checks |= 0x02;
        }
        RESULT[4] = (byte)result;
        if (result == M65_HYPPO_DIR_END)
            checks |= 0x04;
        if (!m65_hyppo_dir_close(fd))
            checks |= 0x08;
    }
    bool holding = !m65_hyppo_dir_open(&held);

    fill_guard();
    set_name(missing_name);
    bool missing_ok = true;
    for (byte i = 0; i < 8; ++i) {
        result = m65_hyppo_read_file(entry.long_name, data + 1, FILE_SIZE, &copied);
        if (result != M65_HYPPO_NOT_FOUND || copied)
            missing_ok = false;
    }
    RESULT[5] = (byte)result;
    if (missing_ok && data_matches(0))
        checks |= 0x10;

    set_name(payload_name);
    result = m65_hyppo_read_file(entry.long_name + 1, data + 1, FILE_SIZE, &copied);
    if (result == M65_HYPPO_BAD_PAGE && !copied &&
        m65_hyppo_read_file((const byte *)0x0100, data + 1, FILE_SIZE, &copied) ==
            M65_HYPPO_BAD_PAGE &&
        !copied && data_matches(0))
        recovery |= 0x01;

    result = m65_hyppo_read_file(entry.long_name, data + 1, SECTOR - 1, &copied);
    RESULT[6] = (byte)(result >> 8);
    if (result == M65_HYPPO_CAPACITY && !copied && data_matches(0))
        checks |= 0x20;

    result = m65_hyppo_read_file(entry.long_name, data + 1, FILE_SIZE - 1, &copied);
    RESULT[7] = (byte)(copied >> 8);
    if (result == M65_HYPPO_CAPACITY && copied == SECTOR && data_matches(SECTOR))
        checks |= 0x40;

    bool repeated = true;
    for (byte i = 0; i < 8; ++i) {
        fill_guard();
        result = m65_hyppo_read_file(entry.long_name, data + 1, FILE_SIZE, &copied);
        if (result || copied != FILE_SIZE || !data_matches(FILE_SIZE))
            repeated = false;
    }
    RESULT[8] = (byte)result;
    RESULT[9] = (byte)copied;
    RESULT[10] = (byte)(copied >> 8);
    if (repeated)
        checks |= 0x80;

    if (holding) {
        result = m65_hyppo_dir_next(held, &entry);
        RESULT[11] = (byte)result;
        if (!result)
            recovery |= 0x02;
        if (!m65_hyppo_dir_close(held))
            recovery |= 0x04;
    }

    for (byte i = 0; i < sizeof(entry.long_name); ++i)
        entry.long_name[i] = 0x41;
    fill_guard();
    result = m65_hyppo_read_file(entry.long_name, data + 1, FILE_SIZE, &copied);
    if (result == M65_HYPPO_NAME_TOO_LONG && !copied && data_matches(0))
        recovery |= 0x08;

    set_name(full_sector_name);
    result = m65_hyppo_read_file(entry.long_name, data + 1, SECTOR, &copied);
    RESULT[12] = (byte)result;
    if (!result && copied == SECTOR && data_matches(SECTOR))
        recovery |= 0x10;

    if (m65_hyppo_dir_open(0) == M65_HYPPO_BAD_BUFFER &&
        m65_hyppo_read_file(entry.long_name, data + 1, FILE_SIZE, 0) ==
            M65_HYPPO_BAD_BUFFER &&
        m65_hyppo_read_file(entry.long_name, 0, FILE_SIZE, &copied) ==
            M65_HYPPO_BAD_BUFFER &&
        !copied && data_matches(SECTOR))
        recovery |= 0x20;

    RESULT[1] = checks;
    RESULT[2] = recovery;
    RESULT[0] = 0x5a;
    return 0;
}
