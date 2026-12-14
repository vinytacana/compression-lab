# Changelog

## 1.0.0

Initial stable terminal MVP release. Provides a C17 Huffman codec, canonical
codes, HUF1 framing and CRC-32 integrity checks. The CLI supports bounded file
compression, decompression, inspection and verification, plus Portuguese
educational demonstrations and an interactive menu using real trace events.

HUF1 retains its existing byte-level contract and remains compatible with
previous implementations. Destination publication refuses replacement and uses
hard links in stable trusted directories. Publication is atomic but does not
provide crash durability. CRC-32 does not authenticate data. Educational input
is limited to 64 bytes and traces to 200 events. The extended web, codec and
benchmark proposals remain deferred. Distributed under the MIT License.

Validation is documented in the accompanying review and CI results.

The implementation was checked locally with 26 CTests each under GCC and Clang in
Debug and Release, plus Clang ASan/UBSan with local leak detection disabled.
An independent reference compared 256 inputs and rejected 373 malformed
containers. The integrated implementation passed all six CI configurations.
