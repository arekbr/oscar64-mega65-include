/* Xemu smoke probe entered through the SYS address in the Oscar64 PRG. */
#define REG8(address) (*(volatile unsigned char *)(address))

int main(void)
{
    REG8(0xd02f) = 0;
    REG8(0xd02f) = 0;
#ifndef OMIT_UNLOCK
    REG8(0xd02f) = 0x47;
    REG8(0xd02f) = 0x53;
#endif
    REG8(0xd020) = 0xa5;

    /* Two guard bytes surround the four-byte destination. */
    REG8(0x1680) = 0x12;
    REG8(0x1681) = 0x11;
    REG8(0x1682) = 0x22;
    REG8(0x1683) = 0x33;
    REG8(0x1684) = 0x44;
    REG8(0x1685) = 0x34;

    /* Enhanced options: F018B (0B), end of options (00). */
    REG8(0x1640) = 0x0b;
    REG8(0x1641) = 0;
    /* FILL, length 4, fill value A6, physical destination $1681. */
    REG8(0x1642) = 3;
    REG8(0x1643) = 4;
    REG8(0x1644) = 0;
    REG8(0x1645) = 0xa6;
    REG8(0x1646) = 0;
    REG8(0x1647) = 0;
    REG8(0x1648) = 0x81;
    REG8(0x1649) = 0x16;
    REG8(0x164a) = 0;
    REG8(0x164b) = 0;
    REG8(0x164c) = 0;
    REG8(0x164d) = 0;

    REG8(0xd702) = 0;
    REG8(0xd704) = 0;
    REG8(0xd701) = 0x16;
#ifndef OMIT_TRIGGER
    REG8(0xd705) = 0x40;
#endif

    /* Absolute transfers keep the probe independent of the stub's BASIC mapping. */
    REG8(0x1601) = REG8(0xd020);
    REG8(0x1602) = REG8(0x1680);
    REG8(0x1603) = REG8(0x1681);
    REG8(0x1604) = REG8(0x1682);
    REG8(0x1605) = REG8(0x1683);
    REG8(0x1606) = REG8(0x1684);
    REG8(0x1607) = REG8(0x1685);
    REG8(0x1600) = 0x5a;
    for (;;)
        ;
}
