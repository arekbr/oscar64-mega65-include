#!/usr/bin/env python3
"""Check MEGA65 register and DMA record accesses in Oscar64's native listings."""
import argparse
import csv
from dataclasses import dataclass
import hashlib
from pathlib import Path
import random
import re
import subprocess
import sys
import tempfile

HERE = Path(__file__).resolve().parent
REPO = HERE.parents[1]
REFS = HERE.parent / "ref"
SINK = 0x1700
RECORD = 0x1800
HEADERS = ("cia", "dmagic", "input", "io", "sid", "vic4")


class CheckError(Exception):
    pass


def verify_refs():
    entries = {}
    for line in (REFS / "SHA256SUMS").read_text().splitlines():
        digest, name = line.split()
        entries[name] = digest
    paths = {str(path.relative_to(REFS)): path for path in REFS.rglob("*")
             if path.is_file() and path.name != "SHA256SUMS"}
    if entries.keys() != paths.keys():
        raise CheckError("references: checksum list does not match files on disk")
    for name, path in paths.items():
        if hashlib.sha256(path.read_bytes()).hexdigest() != entries[name]:
            raise CheckError(f"references: SHA-256 mismatch in {name}")


def one(items, reference):
    matches = list(items)
    if len(matches) != 1:
        raise CheckError(f"reference {reference!r}: expected one match, found {len(matches)}")
    return matches[0]


def bitmask(bits):
    low, high = sorted(int(part) for part in (bits.split("-") if "-" in bits else (bits, bits)))
    return (2 << high) - (1 << low)


@dataclass(frozen=True)
class Register:
    personality: str
    address: int
    end: int | None
    bits: str
    name: str
    text: str


class Sources:
    def __init__(self):
        pattern = re.compile(r"^(GS|C64|C65) \$([0-9A-Fa-f]+)(?:-\$([0-9A-Fa-f]+))?"
                             r"(?:\.([0-7](?:-[0-7])?))?\s+(.*)")
        self.registers = []
        for line in (REFS / "core/iomap.txt").read_text().splitlines():
            match = pattern.match(line)
            if not match:
                continue
            personality, address, end, bits, text = match.groups()
            name = text.split()[0].split("@")[0]
            if text.startswith("= SID#"):
                name = text.split()[1]
            self.registers.append(Register(personality, int(address, 16),
                                           int(end, 16) if end else None, bits or "-", name, text))
        self.docs = {path.name: path.read_text().splitlines() for path in (REFS / "user-guide").glob("*.tex")}
        self.cc65 = dict(re.findall(r"^#define\s+(\w+)\s+(0x[0-9a-fA-F]+)\b",
                                   (REFS / "cc65/mega65.h").read_text(), re.M))

    def register(self, ref):
        personality, sub = ref.split(" ", 1)
        name, _, offset = sub.partition("+")
        name, _, anchor = name.partition("@$")
        name, _, bits = name.partition(".")
        address = int(anchor, 16) if anchor else None
        if name.startswith("$"):
            address, name = int(name[1:], 16), ""
        candidates = [reg for reg in self.registers if reg.personality == personality
                      and (not name or reg.name == name)
                      and (address is None or reg.address == address)
                      and (not bits or reg.bits == bits)]
        # When a name labels both a full byte and a slice, use the whole byte.
        if len(candidates) > 1 and not bits:
            candidates = [reg for reg in candidates if reg.bits == "-"]
        reg = one(candidates, ref)
        if offset:
            resolved = reg.address + int(offset)
            within_range = reg.end is not None and reg.address <= resolved <= reg.end
            # CIA2 TOD minute is absent from iomap but documented in cc65's map.
            cia2_todmin = ref == "C64 CIA2:TODSEC+1" and resolved == 0xdd0a
            if not within_range and not cia2_todmin:
                raise CheckError(f"reference {ref!r}: offset outside the documented range")
            return Register(reg.personality, resolved, None, reg.bits, reg.name, reg.text)
        return reg

    def document(self, ref):
        _, file, number, field = ref.split(":")
        try:
            line = self.docs[file][int(number) - 1]
        except (KeyError, IndexError, ValueError) as error:
            raise CheckError(f"reference {ref!r}: invalid document location") from error
        selection = re.fullmatch(r"(bit|bits|val|num)(?:(<<|>>)(\d+))?", field)
        if not selection:
            raise CheckError(f"reference {ref!r}: invalid field selector")
        mode, direction, shift = selection.groups()
        if mode == "val":
            match = re.search(r"\\\$([0-9a-fA-F]+)", line)
            value = int(match[1], 16) if match else None
        elif mode == "num":
            match = re.search(r"\\%([01]+)\s+\((\d+)\)", line)
            value = int(match[1], 2) if match and int(match[1], 2) == int(match[2]) else None
        else:
            match = re.match(r"\s*(\d+)(?:\s+--\s+(\d+))?\s+&", line)
            bit_range = match and match[2] is not None
            value = None
            if match and (mode == "bits") == bit_range:
                value = bitmask("-".join(match.groups(default=match[1])))
        if value is None:
            raise CheckError(f"reference {ref!r}: field {field} not found")
        if direction == "<<":
            return value << int(shift)
        if direction == ">>":
            return value >> int(shift)
        return value

    def key(self, ref):
        register, index = ref.rsplit("#", 1)
        reg = self.register(register)
        keys = re.findall(r"\$([0-9a-fA-F]{2})\b", reg.text)
        key_number = int(index)
        if not 1 <= key_number <= len(keys):
            raise CheckError(f"reference {ref!r}: key byte not found")
        return reg.address, int(keys[key_number - 1], 16)

    def mask(self, ref):
        if ref.startswith("doc:"):
            return self.document(ref)
        if ref.startswith("cc65:"):
            return int(self.cc65[ref.removeprefix("cc65:")], 16)
        if ref.startswith("iomapopt:"):
            anchor = ref.removeprefix("iomapopt:")
            reg = one((reg for reg in self.registers if "DMAgic job option" in reg.text
                       and reg.text.partition(" = ")[2] == anchor), ref)
            return int(re.search(r"\$([0-9A-Fa-f]{2})", reg.text)[1], 16)
        if ":KEY#" in ref:
            return self.key(ref)[1]
        reg = self.register(ref)
        if reg.bits == "-":
            raise CheckError(f"reference {ref!r}: expected explicit bit(s)")
        return bitmask(reg.bits)

    def sequence(self, ref):
        if ":KEY#" in ref:
            return self.key(ref)
        source, value = ref.rsplit("=", 1)
        addr = self.document(source) if source.startswith("doc:") else self.register(source).address
        return addr, int(value, 16)


@dataclass(frozen=True)
class Row:
    kind: str
    expr: str
    ref: str


def rows(table):
    result = []
    with table.open() as stream:
        reader = csv.DictReader(stream, delimiter="\t")
        if reader.fieldnames != ["kind", "expr", "ref", "note"]:
            raise CheckError("expected.tsv: invalid column names")
        for entry in reader:
            kind, expr, ref, note = (entry[key].strip() for key in reader.fieldnames)
            if kind not in {"B", "W", "R", "M", "O", "S"} or not expr or not ref:
                raise CheckError(f"expected.tsv:{reader.line_num}: invalid row")
            if "{n}" not in expr:
                result.append(Row(kind, expr, ref))
                continue
            first, last = map(int, re.match(r"n=(\d+)\.\.(\d+)$", note).groups())
            result.extend(Row(kind, expr.format(n=n), ref.format(n=n)) for n in range(first, last + 1))
    if len({row.expr for row in result}) != len(result):
        raise CheckError("expected.tsv: duplicate C expressions")
    return result


def addresses(sources, row):
    refs = row.ref.split("|")
    if row.kind == "O":
        return tuple(RECORD + sources.document(ref) for ref in refs)
    return tuple(sources.register(ref).address for ref in refs)


def make_probe(sources, batch, drop):
    expected = []
    lines = []
    values = list(range(1, 256))
    random.Random(6502).shuffle(values)
    markers = iter(values)

    for index, row in enumerate(batch):
        # Every write is tagged with a different value in this batch.
        if row.kind == "S":
            code = f"{row.expr};"
            checks = [("write", *sources.sequence(ref)) for ref in row.ref.split(";")]
        elif row.kind == "M":
            value = 0
            for ref in row.ref.split(";"):
                value |= sources.mask(ref)
            code = f"PROBE_BYTE(0x{SINK + index:04x}) = {row.expr};"
            checks = [("write", SINK + index, value)]
        else:
            locations = addresses(sources, row)
            if row.kind == "R":
                code = f"PROBE_BYTE(0x{SINK + index:04x}) = {row.expr};"
                checks = [("read", locations[0], None), ("write", SINK + index, ("read", locations[0]))]
            else:
                data = [next(markers) for _ in locations]
                # Keep this probe's word value valid even in the byte mutant.
                # The missing write to the high byte is then caught in the listing.
                if row.expr == "vic4.line_step":
                    data[1] = 0
                value = int.from_bytes(bytes(data), "little")
                code = f"{row.expr} = 0x{value:04x};"
                checks = [("write", addr, byte) for addr, byte in zip(locations, data)]
        if row.expr != drop:
            lines.append("    " + code)
        expected.extend((row.expr, check) for check in checks)

    includes = "\n".join(f"#include <mega65/{header}.h>" for header in HEADERS)
    source = f"""{includes}
#define job (*(struct DMAJobF018B *)0x{RECORD:04x})
#define PROBE_BYTE(address) (*(volatile byte *)(address))
int main(void)
{{
{chr(10).join(lines)}
    return 0;
}}
"""
    return source, expected


INSTRUCTION = re.compile(r"^([0-9a-f]{4}) : ([0-9a-f]{2}) ([0-9a-f]{2}|__) ([0-9a-f]{2}|__)"
                         r" ([A-Z]{3})(?:[ \t]+(.*?))?[ \t]*(?:;.*)?$", re.M)
TRANSFER = {"TAX": ("A", "X"), "TAY": ("A", "Y"), "TXA": ("X", "A"), "TYA": ("Y", "A")}


def trace_listing(listing):
    """Follow the small straight-line probe and its JSR/RTS calls using encoded operands.

    Propagate constants through registers and zero page. A hardware load carries
    its origin instead of a fabricated value. Refuse unrecognised instructions.
    """
    instructions = {}
    for pc, opcode, low, high, mnemonic, operand in INSTRUCTION.findall(listing):
        data = bytes.fromhex(" ".join(part for part in (low, high) if part != "__"))
        instructions[int(pc, 16)] = (int(opcode, 16), data, mnemonic, operand.strip())
    main_at = listing.index("\nmain:") if "\nmain:" in listing else -1
    first = INSTRUCTION.search(listing, main_at) if main_at >= 0 else None
    if not first:
        raise CheckError("listing: entry main not found")
    pc = int(first[1], 16)
    registers = dict.fromkeys("AXY")
    memory = {}
    calls = []
    trace = []
    carry = None

    def read(address):
        if address < 0x100:
            return memory.get(address)
        trace.append(("read", address, None))
        return ("read", address)

    def write(address, value):
        if address < 0x100:
            memory[address] = value
        else:
            trace.append(("write", address, value))

    for _ in range(10000):
        if pc not in instructions:
            raise CheckError(f"listing: instruction missing at ${pc:04X}")
        opcode, data, name, operand = instructions[pc]
        next_pc = pc + len(data) + 1
        target = int.from_bytes(data, "little")
        immediate = operand.startswith("#")
        if operand.endswith((",x", ",y", ",X", ",Y")):
            raise CheckError(f"listing: unsupported indexed access at ${pc:04X}: {name} {operand}")
        if name in {"LDA", "LDX", "LDY"}:
            registers[name[-1]] = target if immediate else read(target)
        elif name in {"STA", "STX", "STY"}:
            write(target, registers[name[-1]])
        elif name in TRANSFER:
            src, dst = TRANSFER[name]
            registers[dst] = registers[src]
        elif name in {"INX", "DEX", "INY", "DEY"}:
            reg = name[-1]
            registers[reg] = (registers[reg] + (1 if name.startswith("IN") else -1)) & 255
        elif name in {"AND", "ORA", "EOR"}:
            value = target if immediate else read(target)
            registers["A"] = {"AND": int.__and__, "ORA": int.__or__, "EOR": int.__xor__}[name](
                registers["A"], value)
        elif name in {"LSR", "ROR", "ASL", "ROL"}:
            value = read(target) if data else registers["A"]
            incoming = carry if name in {"ROR", "ROL"} else 0
            if name in {"LSR", "ROR"}:
                shifted, carry = (value >> 1) | (incoming << 7), value & 1
            else:
                shifted, carry = ((value << 1) & 255) | incoming, value >> 7
            if data:
                write(target, shifted)
            else:
                registers["A"] = shifted
        elif name in {"CLC", "SEC"}:
            carry = int(name == "SEC")
        elif name == "JSR":
            calls.append(next_pc)
            next_pc = target
        elif name == "JMP" and opcode == 0x4c:
            next_pc = target
        elif name == "RTS":
            if not calls:
                return trace
            next_pc = calls.pop()
        else:
            raise CheckError(f"listing: unsupported instruction at ${pc:04X}: {name} {operand}")
        pc = next_pc
    raise CheckError("listing: probe did not return")


def compile_program(compiler, machine, optimization, output, source, include=None):
    cmd = [compiler, f"-tm={machine}", "-n", f"-O{optimization}", f"-o={output}"]
    if include is not None:
        cmd.append(f"-i={include}")
    result = subprocess.run([*cmd, str(source)], cwd=source.parent, text=True, capture_output=True)
    diagnostics = result.stdout + result.stderr
    if result.returncode or re.search(r"\bwarning\b", diagnostics, re.I):
        raise CheckError(f"compilation {source.name} -O{optimization}: {diagnostics.strip()}")


def describe(check):
    operation, addr, value = check
    return f"{operation} ${addr:04X}" + (f"={value:02X}" if isinstance(value, int) else
                                         f"={value}" if value is not None else "")


def verify_listing(compiler, include, table, drop, directory):
    verify_refs()
    sources = Sources()
    entries = rows(table)
    if drop and drop not in {row.expr for row in entries}:
        raise CheckError(f"drop: expression {drop!r} not in table")
    count = 0
    for start in range(0, len(entries), 110):
        batch = entries[start:start + 110]
        source_text, expected = make_probe(sources, batch, drop)
        for optimization in (0, 2):
            stem = directory / f"probe_{start}_{optimization}"
            source = stem.with_suffix(".c")
            source.write_text(source_text)
            compile_program(compiler, "mega65", optimization, stem.with_suffix(".prg"), source, include)
            actual = trace_listing(stem.with_suffix(".asm").read_text())
            for index, (expr, check) in enumerate(expected):
                if index >= len(actual) or check != actual[index]:
                    got = describe(actual[index]) if index < len(actual) else "missing access"
                    raise CheckError(f"listing -O{optimization}: {expr}: expected {describe(check)}, got {got}")
            if len(actual) != len(expected):
                raise CheckError(f"listing -O{optimization}: unexpected excess accesses {actual[len(expected):]}")
        count += len(expected)
    print(f"WYNIK: {len(entries)} expressions, {count} accesses each at -O0 and -O2")


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--oscar64", required=True)
    parser.add_argument("--include", type=Path, default=REPO / "include")
    parser.add_argument("--table", type=Path, default=HERE / "expected.tsv")
    parser.add_argument("--artifacts", type=Path)
    parser.add_argument("--drop")
    parser.add_argument("--expect-fail", type=str, metavar="DIAGNOSTIC")
    args = parser.parse_args()
    try:
        if args.artifacts:
            args.artifacts.mkdir(parents=True, exist_ok=True)
            verify_listing(args.oscar64, args.include.resolve(), args.table, args.drop, args.artifacts.resolve())
        else:
            with tempfile.TemporaryDirectory(prefix="mega65-p1-") as directory:
                verify_listing(args.oscar64, args.include.resolve(), args.table, args.drop, Path(directory))
    except (CheckError, OSError, TypeError, ValueError, IndexError, KeyError) as error:
        print(f"!! {error}", file=sys.stderr)
        if args.expect_fail and args.expect_fail in str(error):
            print("WYNIK: expected failure detected")
            return 0
        return 1
    if args.expect_fail:
        print(f"!! expected failure {args.expect_fail!r} did not occur", file=sys.stderr)
        return 1
    return 0


if __name__ == "__main__":
    sys.exit(main())
