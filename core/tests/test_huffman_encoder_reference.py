"""Independent deterministic Huffman and HUF1 reference for the native encoder."""
if not __debug__:
    raise SystemExit('Reference tests require Python assertions enabled')

import heapq
import random
import struct
import subprocess
import sys
import zlib
from collections import Counter

def reference(data):
    frequencies = Counter(data)
    heap = []
    nodes = []
    for symbol in sorted(frequencies):
        ident = len(nodes)
        nodes.append(symbol)
        heapq.heappush(heap, (frequencies[symbol], symbol, ident))
    while len(heap) > 1:
        w1, s1, i1 = heapq.heappop(heap)
        w2, s2, i2 = heapq.heappop(heap)
        ident = len(nodes)
        nodes.append((i1, i2))
        heapq.heappush(heap, (w1 + w2, min(s1, s2), ident))
    lengths = {}
    if heap:
        todo = [(heap[0][2], 0)]
        while todo:
            index, depth = todo.pop()
            node = nodes[index]
            if isinstance(node, int):
                lengths[node] = max(depth, 1)
            else:
                todo.extend((child, depth + 1) for child in node)
    codes = {}
    value = previous = 0
    for length, symbol in sorted((n, s) for s, n in lengths.items()):
        value <<= length - previous
        codes[symbol] = format(value, '0%db' % length)
        value += 1
        previous = length
    bits = ''.join(codes[b] for b in data)
    padded = bits + '0' * (-len(bits) % 8)
    payload = bytes(int(padded[i:i+8], 2) for i in range(0, len(padded), 8))
    pairs = bytes(x for symbol in sorted(lengths) for x in (symbol, lengths[symbol]))
    return struct.pack('<4sBBQQHI', b'HUF1', 0, 0, len(data), len(bits), len(lengths), zlib.crc32(data)) + pairs + payload

def check(data):
    expected = reference(data)
    actual = subprocess.run([sys.argv[1]], input=data, stdout=subprocess.PIPE, check=True).stdout
    assert actual == expected, (data.hex(), expected.hex(), actual.hex())
    return actual

vectors = [(b'', 28, 0), (b'A'*9, 32, 0x3375c089),
           (b'ABRACADABRA', 41, 0x9ae96b5f), (bytes(range(256)), 796, 0x29058c73)]
for data, size, crc in vectors:
    result = check(data)
    assert len(result) == size and struct.unpack_from('<I', result, 24)[0] == crc
assert check(b'ABRACADABRA').hex() == '4855463100000b00000000000000170000000000000005005f6be99a4101420343044404520269cf68'
rng = random.Random(20261214)
cases = [bytes([0, 255, 0, 128, 1]), b'X'*1000, bytes(range(64))*5, b'A'*1000+b'BCDE']
cases += [bytes(rng.randrange(256) for _ in range(rng.randrange(0, 1024))) for _ in range(200)]
for data in cases:
    first = check(data)
    assert check(data) == first
print('4 golden vectors and 204 binary inputs verified twice against independent Huffman reference')
