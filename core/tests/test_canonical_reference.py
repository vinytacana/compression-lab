"""Compare the production C core against a Python integer canonical oracle."""
import random
import subprocess
import sys

rng = random.Random(7127)
cases = []
for trial in range(2000):
    depths = [0]
    for _ in range(rng.randrange(1, 256)):
        candidates = [i for i, depth in enumerate(depths) if depth < 255]
        depth = depths.pop(rng.choice(candidates))
        depths.extend((depth + 1, depth + 1))
    lengths = bytearray(256)
    for symbol, depth in zip(rng.sample(range(256), len(depths)), depths):
        lengths[symbol] = depth
    cases.append((b"L", bytes(lengths), f"tree {trial}"))

for trial in range(500):
    cases.append((b"H", bytes(rng.randrange(256) for _ in range(256)),
                  f"histogram {trial}"))

request = b"".join(mode + data for mode, data, _ in cases)
process = subprocess.run([sys.argv[1]], input=request, stdout=subprocess.PIPE,
                         stderr=subprocess.PIPE, check=False)
if process.returncode:
    raise SystemExit(f"reference driver failed ({process.returncode}): "
                     f"{process.stderr.decode(errors='replace')}")
record_size = 256 + 256 * 33
if len(process.stdout) != len(cases) * record_size:
    raise SystemExit(f"unexpected driver output length {len(process.stdout)}")

for index, (mode, supplied, label) in enumerate(cases):
    record = process.stdout[index * record_size:(index + 1) * record_size]
    lengths = record[:256]
    if mode == b"L" and lengths != supplied:
        raise AssertionError(f"{label}: input lengths changed")
    expected = [bytes(32) for _ in range(256)]
    number = 0
    previous = 0
    for symbol in sorted((i for i in range(256) if lengths[i]),
                         key=lambda i: (lengths[i], i)):
        length = lengths[symbol]
        number <<= length - previous
        if number >= 1 << length:
            raise AssertionError(f"{label}: oracle overflow at symbol {symbol}")
        expected[symbol] = (number << (256 - length)).to_bytes(32, "big")
        number += 1
        previous = length
    for symbol in range(256):
        start = 256 + symbol * 33
        actual_length = record[start]
        actual = record[start + 1:start + 33]
        if actual_length != lengths[symbol] or actual != expected[symbol]:
            raise AssertionError(
                f"{label}, symbol {symbol}: length {actual_length} expected "
                f"{lengths[symbol]}, bytes {actual.hex()} expected {expected[symbol].hex()}")
print("Verified 2000 complete trees and 500 F05/F06 histogram cases")
