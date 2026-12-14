# Compression Lab 1.0.0 release notes

The terminal MVP combines a byte-oriented C17 Huffman codec with safe file
commands and Brazilian Portuguese lessons. Demonstrations use actual greedy
merges, construction and canonical trees, encoding and decoding events, payload
packing, checksum verification and complete container statistics.

HUF1 remains compatible with previous project versions. Linux/POSIX file
operations require stable trusted directories and a filesystem supporting hard
links. Output is never intentionally overwritten. Atomic publication does not
guarantee crash durability. CRC-32 detects accidental corruption and does not
provide authentication. Demonstrations accept up to 64 bytes and 200 trace
events. Backend, web and additional compression formats remain deferred.

Build with CMake 3.22 or newer, GCC or Clang and a build tool. Python 3 is needed
for tests. See README for build commands and examples. Distributed under the MIT License.

The implementation passed 26 CTests in GCC and Clang Debug and Release and in
Clang ASan/UBSan. Local leak detection was disabled. An independent reference
covered 256 inputs and 373 malformed containers. All six CI configurations passed on the integrated implementation, including remote sanitizer tests with leak detection enabled.
