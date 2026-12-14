# HUF1 container format

HUF1 stores a canonical Huffman code-length table and an MSB-first payload. All multibyte integers use little-endian byte order. The first 28 bytes contain ASCII `HUF1`, a zero flags byte, a zero reserved byte, the original byte count as uint64, the payload bit count as uint64, the number of symbols as uint16, and the CRC-32 of the original data as uint32. The fixed header is followed by symbol and code-length byte pairs in strictly increasing symbol order, then the payload. There are no trailing bytes. Unused low bits of the last payload byte are zero.

The empty representation has zero size, bit count, symbol count and checksum. A singleton uses length one and a zero bit for each original byte. Nonempty tables contain at most 256 distinct symbols and use complete canonical code lengths, except for the singleton convention. Canonical assignment orders by length and then symbol. The container API also checks necessary bounds on the declared bit count and requires each listed symbol to be usable at least once.

The C API in `compression_lab/huf1.h` measures, serializes and parses a single in-memory container. The caller provides an output size limit and owns all buffers. A parsed view borrows its payload from the input buffer. Input and output objects and spans must not overlap. Failures leave outputs unchanged. The API uses bounded stack storage and performs no file I/O or heap allocation.

The CRC is CRC-32/ISO-HDLC, with polynomial `0x04C11DB7`, reflected polynomial `0xEDB88320`, initial value and final XOR `0xFFFFFFFF`, and reflected input and output. Its check value for `123456789` is `0xCBF43926`. Parsing transports the declared checksum and validates that the empty checksum is zero. It does not decode the payload or verify the checksum of original data. CRC detects accidental corruption and does not authenticate data.

A decoder must enforce an output limit, consume exactly the declared payload bits, end on a code boundary, produce the declared number of bytes, confirm every listed symbol was used, and verify the CRC before exposing output. These decoding operations are not yet implemented.
