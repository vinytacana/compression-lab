"""Independent HUF1 fixtures and seeded canonical payloads through the C API."""
if not __debug__:
    raise SystemExit('Reference tests require Python assertions enabled')

import hashlib
import random
import struct
import subprocess
import sys
import zlib

DRIVER = sys.argv[1]

def run(data, valid=True):
    result = subprocess.run([DRIVER], input=data, stdout=subprocess.PIPE, check=False)
    if valid:
        assert result.returncode == 0, (len(data), result.returncode, data.hex())
        assert result.stdout == data, (len(data), result.stdout.hex(), data.hex())
    else:
        assert result.returncode == 3, (len(data), result.returncode, data.hex())

def container(data, lengths):
    codes = {}
    value = previous = 0
    for length, symbol in sorted((length, symbol) for symbol, length in lengths.items()):
        value <<= length - previous
        assert value < 1 << length
        codes[symbol] = (value, length)
        value += 1
        previous = length
    if len(lengths) > 1:
        assert value == 1 << previous
    bits = ''.join(format(codes[b][0], '0%db' % codes[b][1]) for b in data)
    padded = bits + '0' * (-len(bits) % 8)
    payload = bytes(int(padded[i:i+8], 2) for i in range(0, len(padded), 8))
    pairs = bytes(x for item in sorted(lengths.items()) for x in item)
    return struct.pack('<4sBBQQHI', b'HUF1', 0, 0, len(data), len(bits), len(lengths), zlib.crc32(data)) + pairs + payload

def parse_reference(blob):
    magic, flags, reserved, size, bits, count, crc = struct.unpack_from('<4sBBQQHI', blob)
    assert magic == b'HUF1' and flags == reserved == 0
    pairs = [tuple(blob[28+2*i:30+2*i]) for i in range(count)]
    assert pairs == sorted(pairs) and len(dict(pairs)) == count
    assert len(blob) == 28 + 2*count + (bits+7)//8
    if bits % 8:
        assert blob[-1] & ((1 << (8-bits%8))-1) == 0
    return size, bits, crc, dict(pairs)

fixtures = [
    (b'', {}, 'e030fa5ab2b97ba5b357b9f877c6781c8d4678e3045b6990d9e309bbb65dd26d'),
    (b'A'*9, {65:1}, 'f0d5c9b9b1ad1b7e36afbcb38305c62c449e3a55459265eddc6edd1ef48b466f'),
    (b'ABRACADABRA', dict(zip(b'ABCDR', [1,3,4,4,2])), '50ad4265b252a76ae31179fa42f881b37a6f4fde4514b8672c07a350a1853ac1'),
    (bytes(range(256)), {i:8 for i in range(256)}, '464e1e32d179a794c5e700b602a6d89ce1592c203725732cd10691aed6ed9b6c'),
]
for data, lengths, digest in fixtures:
    blob = container(data, lengths)
    assert hashlib.sha256(blob).hexdigest() == digest
    size, _, crc, parsed = parse_reference(blob)
    assert (size, crc, parsed) == (len(data), zlib.crc32(data), lengths)
    run(blob)
    for end in range(len(blob)):
        run(blob[:end], False)
    run(blob + b'\x00', False)

rng = random.Random(94109)
for _ in range(150):
    count = rng.randrange(2, 65)
    depths = [1, 1]
    while len(depths) < count:
        idx = rng.randrange(len(depths))
        d = depths.pop(idx) + 1
        depths.extend([d, d])
    symbols = rng.sample(range(256), count)
    lengths = dict(zip(symbols, depths))
    data = bytes(symbols + rng.choices(symbols, k=rng.randrange(120)))
    blob = container(data, lengths)
    assert parse_reference(blob)[3] == lengths
    run(blob)

lengths = {i:i+1 for i in range(254)}
lengths[254] = lengths[255] = 255
run(container(bytes(range(256)), lengths))
print('4 golden vectors, all truncation boundaries, 150 seeded trees and 255-bit comb passed')

# Mutate structural fields and verify that C rejects them without changing its view.
base = container(b'ABRACADABRA', dict(zip(b'ABCDR', [1,3,4,4,2])))
for offset in (0, 1, 2, 3, 4, 5):
    for bit in range(8):
        mutated = bytearray(base)
        mutated[offset] ^= 1 << bit
        run(mutated, False)
for offset, value in ((22, 255), (23, 1), (29, 0), (30, 0x41), (28, 0x50), (40, 0x69)):
    mutated = bytearray(base)
    mutated[offset] = value
    run(mutated, False)
# A nonempty checksum is opaque to structural validation.
mutated = bytearray(base)
mutated[24] ^= 1
run(mutated)
print('malformed field mutations and opaque nonempty CRC passed')

# Seeded arbitrary mutations must either be rejected or serialize identically.
for _ in range(200):
    mutated = bytearray(base)
    for __ in range(rng.randrange(1, 4)):
        pos = rng.randrange(len(mutated))
        mutated[pos] ^= 1 << rng.randrange(8)
    result = subprocess.run([DRIVER], input=mutated, stdout=subprocess.PIPE, check=False)
    assert result.returncode in (0, 3, 6), (result.returncode, mutated.hex())
    if result.returncode == 0:
        assert result.stdout == mutated
print('200 seeded malformed or structurally valid mutations passed')

# Explicit edge cases cover special containers and deep invalid tables.
empty = container(b'', {})
single = container(b'A' * 9, {65: 1})
for offset in (6, 14, 24):
    damaged = bytearray(empty)
    damaged[offset] = 1
    run(damaged, False)
for offset, value in ((14, 8), (29, 2), (30, 128)):
    damaged = bytearray(single)
    damaged[offset] = value
    run(damaged, False)
for bit in range(7):
    damaged = bytearray(single)
    damaged[-1] |= 1 << bit
    run(damaged, False)
for lengths_bad in ({0: 1, 1: 1, 2: 1}, {0: 2, 1: 2},
                    {0: 1, 1: 2, 2: 3, 3: 3, 4: 3}):
    pairs = bytes(x for pair in sorted(lengths_bad.items()) for x in pair)
    member = struct.pack('<4sBBQQHI', b'HUF1', 0, 0, 10, 20,
                         len(lengths_bad), 0) + pairs + b'\0\0\0'
    run(member, False)
run(base + base, False)
print('empty, singleton, padding, codebook and trailing member cases passed')
