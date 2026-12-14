"""Independent HUF1 construction and decoding for the production C codec."""
if not __debug__:
    raise SystemExit('Reference tests require Python assertions enabled')

import random
import struct
import subprocess
import sys
import zlib

DRIVER = sys.argv[1]

def codes_for(lengths):
    result = {}
    value = previous = 0
    for length, symbol in sorted((v,k) for k,v in lengths.items()):
        value <<= length - previous
        assert value < (1 << length)
        result[symbol] = format(value, '0%db' % length)
        value += 1
        previous = length
    if len(lengths) > 1:
        assert value == 1 << previous
    return result

def make(data, lengths, bit_override=None, crc_override=None, size_override=None):
    codes = codes_for(lengths)
    bits = ''.join(codes[b] for b in data) if bit_override is None else bit_override
    padded = bits + '0' * (-len(bits) % 8)
    payload = bytes(int(padded[i:i+8],2) for i in range(0,len(padded),8))
    header = struct.pack('<4sBBQQHI', b'HUF1', 0, 0, len(data) if size_override is None else size_override,
                         len(bits), len(lengths), zlib.crc32(data) if crc_override is None else crc_override)
    return header + bytes(x for pair in sorted(lengths.items()) for x in pair) + payload

def decode_python(blob):
    magic,flags,reserved,n,bits,k,crc=struct.unpack_from('<4sBBQQHI',blob)
    assert magic==b'HUF1' and flags==reserved==0
    lengths=dict(zip(blob[28:28+2*k:2], blob[29:28+2*k:2]))
    reverse={v:k for k,v in codes_for(lengths).items()}
    payload=blob[28+2*k:]
    text=''.join(format(x,'08b') for x in payload)[:bits]
    result=bytearray(); current=''
    for bit in text:
        current+=bit
        if current in reverse:
            result.append(reverse[current]); current=''
    assert not current and len(result)==n and zlib.crc32(result)==crc
    assert set(result)==set(lengths)
    return bytes(result)

def run(mode, data, valid=True):
    result=subprocess.run([DRIVER,mode],input=data,stdout=subprocess.PIPE,check=False)
    assert result.returncode==(0 if valid else 3), (mode,result.returncode,data.hex())
    return result.stdout

fixtures=[(b'',{}),(b'A'*9,{65:1}),(b'ABRACADABRA',dict(zip(b'ABCDR',[1,3,4,4,2]))),
          (bytes(range(256)),dict.fromkeys(range(256),8)),
          (b'A'*10+b'BC',{65:2,66:2,67:1})]
comb={i:i+1 for i in range(254)}; comb[254]=comb[255]=255
fixtures.append((bytes(range(256)),comb))
for data,lengths in fixtures:
    blob=make(data,lengths)
    assert decode_python(blob)==data and run('d',blob)==data
    encoded=run('e',data)
    assert decode_python(encoded)==data

lengths={65:1,66:2,67:2}
# All pass the HUF1 structural parser and have declared lengths within bounds.
invalid=[make(b'AABB',lengths,bit_override='001010'),  # unused C, CRC of AABB
         make(b'AAC',lengths,bit_override='00111'),     # three bytes then unfinished code
         make(b'CCC',lengths,bit_override='111111',size_override=4), # too few
         make(b'AAAA',lengths,bit_override='000000'),   # too many
         make(b'ABC',lengths,crc_override=0),           # wrong checksum
         make(b'ABC',lengths,bit_override='01011',crc_override=zlib.crc32(b'ACB'))]
for blob in invalid:
    run('p',blob)  # Prove the structure passes before testing decoding.
    run('d',blob,False)

rng=random.Random(20261215)
for _ in range(80):
    count=rng.randrange(2,65)
    depths=[1,1]
    while len(depths)<count:
        idx=rng.randrange(len(depths)); depth=depths.pop(idx)+1
        depths.extend([depth,depth])
    symbols=rng.sample(range(256),count)
    lengths=dict(zip(symbols,depths))
    data=bytes(symbols+rng.choices(symbols,k=rng.randrange(100)))
    blob=make(data,lengths)
    assert decode_python(blob)==data and run('d',blob)==data
cases=[bytes([0,255,0,128]),b'A'*2000,b'Z'*1000+b'ABCD',bytes(range(256))*3]
cases += [bytes(rng.randrange(256) for _ in range(rng.randrange(0,1200))) for _ in range(200)]
for data in cases:
    encoded=run('e',data)
    assert decode_python(encoded)==data
    assert run('d',encoded)==data
print('6 independent fixtures, 80 random Python codebooks, 6 integrity failures and 204 seeded round trips passed')
