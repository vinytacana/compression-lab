"""Regression checks for reference-driver limits and Python optimization."""
import os
import struct
import subprocess
import sys

python, decoder, huf1, encoder, source = sys.argv[1:]
def check(cmd, data, expected):
    result = subprocess.run(cmd, input=data, stdout=subprocess.PIPE, stderr=subprocess.PIPE)
    if result.returncode != expected:
        raise RuntimeError((cmd, len(data), expected, result.returncode, result.stderr))
    return result.stdout

def single(n):
    return struct.pack('<4sBBQQHI', b'HUF1', 0, 0, n, n, 1, 0) + b'A\1' + bytes((n+7)//8)

check([decoder, 'p'], b'bad', 3)
check([decoder, 'p'], single(1), 0)
check([decoder, 'p'], struct.pack('<4sBBQQHI', b'HUF1',0,0,65537,65537,1,0)+b'A\1', 6)
for path, mode, cap in [(decoder, ['e'], 65536), (encoder, [], 4096)]:
    for n in (cap-1, cap): check([path]+mode, b'A'*n, 0)
    check([path]+mode, b'A'*(cap+1), 8)
for n in (65288,65296): check([huf1], single(n), 0)
check([huf1], single(65296)+b'!', 8)
for n, status in [(1000000,3),(1000001,6)]:
    check([huf1], struct.pack('<4sBBQQHI',b'HUF1',0,0,n,n,1,0)+b'A\1', status)
for name in ('test_huf1_reference.py', 'test_huffman_encoder_reference.py','test_huffman_decoder_reference.py'):
    script = os.path.join(source,name)
    for options in ([], ['-O']):
        result=subprocess.run([python]+options+[script, os.devnull], stdout=subprocess.PIPE, stderr=subprocess.PIPE)
        if result.returncode == 0: raise RuntimeError((script, options, 'accepted incorrect driver'))
print('Reference driver and optimization regressions passed')
