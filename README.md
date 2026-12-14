# Compression Lab

> From the greedy paradigm to modern compression: an interactive educational laboratory for Huffman coding, classic compression techniques, and real-world file formats.

## Current Status

**Stage:** The native C17 Huffman codec, file CLI, and educational terminal laboratory are implemented.

The C17 library/CLI build system, CTest smoke suite, and GitHub Actions workflow are in place. The core includes bounded bitstream operations, an in-memory HUF1 container API, and in-memory Huffman encoding and decoding. RHF1 parsing, HTTP endpoints, the web UI, and measured benchmarks remain planned.

| Area | Status | Notes |
|---|---|---|
| Repository foundation (`README.md`, `CONTRIBUTING.md`, `.editorconfig`, `.gitignore`, PR template) | **Implemented** | Conventions, contribution workflow, and artifact exclusions |
| Native C17 build, CLI, CTest suite, and CI | **Implemented** | Core version/status API, `--help`/`--version` CLI, GCC/Clang/sanitizer builds |
| Native Huffman foundations | **Implemented** | [Byte histogram](core/include/compression_lab/histogram.h), [deterministic min-heap](core/include/compression_lab/min_heap.h), [tree construction](core/include/compression_lab/huffman_tree.h), [code lengths](core/include/compression_lab/huffman_lengths.h), and [canonical codes](core/include/compression_lab/canonical_codes.h) |
| Bitstream and HUF1 container | **Implemented** | MSB-first bit I/O and [structural container validation](docs/format-huf1.md) before decoding |
| Huffman encoder, decoder and CRC-32 | **Implemented** | In-memory HUF1 codec with caller-owned workspaces |
| Educational trace and terminal laboratory | **Implemented** | Bounded native events, demonstrations, and menu |
| RHF1 | **Planned** | Not yet implemented |
| Python / FastAPI backend service | **Planned** | Not yet implemented |
| React / TypeScript / D3.js educational UI | **Planned** | Not yet implemented |
| Benchmarks and real-world format inspection | **Planned** | Not yet implemented |

## Terminal MVP

The immediate goal is a terminal-based educational compression laboratory. The native Huffman codec is implemented. The file commands (`compress`, `decompress`, `inspect`, and `verify`) are implemented. Bounded execution traces, ASCII visualizations, noninteractive demonstrations, a no-color option, and an interactive menu are available.

The web interface and backend, Docker deployment, additional algorithms, file format inspection, and advanced benchmarking remain future work.

## Educational Purpose

**Compression Lab** is an academic and portfolio project built to study, implement, and evaluate lossless compression algorithms transparently. Rather than trying to outperform mature industrial libraries, the project makes internal data structures, greedy decisions, bit-level encoding, and container overhead directly inspectable while keeping theoretical models clearly separated from measured file outputs.

The project connects three complementary layers:

1. **Theory:** greedy choice proofs, optimal substructure, prefix-free binary codes, min-heap priority queues, and Shannon entropy.
2. **Systems implementation:** a byte-oriented native C17 core with explicit bit packing, framing headers, integrity checksums, and round-trip verification.
3. **Real-world formats and comparisons:** inspecting how entropy coding and dictionary or run-length stages behave inside formats such as DEFLATE/ZIP, PNG, and JPEG, alongside reference codecs.

Repository-facing code, technical documentation, commit messages, and pull requests are written in English; the educational terminal interface and teaching explanations use Brazilian Portuguese.

## Huffman Coding and the Greedy Paradigm

Created by David A. Huffman in 1952, Huffman coding is a classical example of a **greedy algorithm** that produces an optimal solution for symbol-by-symbol prefix-free coding under known positive frequencies $f_i$:

$$\min \sum_i f_i \, d_i$$

where $d_i$ is the depth (code length in bits) of symbol $i$ in the binary coding tree.

- **Greedy choice and optimal substructure:** at each step, selecting and merging the two nodes with the smallest weights via a min-heap preserves the existence of an optimal prefix-free tree. Repeating this local choice yields a globally optimal weighted path length for the zero-order symbol model.
- **Prefix-free decoding:** because every symbol sits at a leaf, no codeword is a prefix of another, allowing sequential bit-by-bit decoding without delimiters.
- **Shannon entropy vs. actual files:** for symbol probabilities $p_i = f_i / N$, zero-order entropy is $H(X) = -\sum_i p_i \log_2(p_i)$ and average code length is $L = \sum_i p_i d_i$. For two or more positive-probability symbols, $H \le L < H + 1$ holds for the raw codewords; complete compressed files also account for header metadata, symbol length tables, and byte-alignment padding.
- **Construction tree vs. canonical codes:** exact canonical code bit patterns can differ from those read directly off the greedy construction tree while preserving identical optimal code lengths and enabling compact header serialization.

## Planned Architecture

The following extended architecture is deferred. The current terminal MVP runs the native library directly:

```text
React / TypeScript / Vite + D3.js UI (planned)
  └── HTTP API (JSON traces & binary streams)
        └── Python / FastAPI backend (planned)
              └── Explicit subprocess calls (no shell pipeline, bounded resources)
                    └── Native C17 core & CLI + reference codec adapters (planned)
```

### Proposed C17 Compression Core

- Standalone C17 library and CLI built with CMake (targeting GCC and Clang, CTest, and sanitizer builds).
- Raw byte alphabet (`0..255`) with checked `uint64_t` frequency accounting and deterministic min-heap tie-breaking.
- Separation between greedy tree construction and canonical code assignment (safely supporting code lengths up to 255 bits).
- Explicit MSB-first bitstream reader/writer, custom binary framing (`HUF1`) with CRC32 integrity verification, and strict validation on decode.
- Deterministic execution events support educational playback. RLE, hybrid `RHF1`, and educational LZ77 modules remain planned.

### Planned FastAPI Integration

- Python / FastAPI orchestration layer exposing health, trace, compression, decompression, inspection, and benchmark endpoints.
- Untrusted-input validation, bounded upload/output sizes, execution timeouts, isolated temporary files, and structured error mapping around the native CLI and reference inspection tools.

### Planned React and D3.js Visualization

- Desktop-friendly web application built with React, TypeScript, Vite, and D3.js/SVG (educational UI in Brazilian Portuguese).
- Interactive Huffman tree and min-heap playback (step forward/back, play/pause, speed, and keyboard controls), synchronized pseudocode highlighting, encoding/decoding path tracing, canonical code table, and separated entropy vs. container size metrics.
- Later modules for RLE runs, LZ77 sliding-window matching, reproducible benchmark charts/exports, and educational inspection of ZIP/DEFLATE, PNG, and JPEG stages.

## Building and Testing the Native Core

**Prerequisites:** CMake (`>= 3.22`), a C17 compiler (`GCC` or `Clang`), a build tool such as GNU Make or Ninja, and Python 3 for the CTest reference tests. Python is a test-only dependency. Out-of-source builds are required; configuring inside `core/` is rejected.

### Debug and Release Builds

```bash
cmake -S core -B build/debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/debug
ctest --test-dir build/debug --output-on-failure
```

To build in `Release` mode:

```bash
cmake -S core -B build/release -DCMAKE_BUILD_TYPE=Release
cmake --build build/release
ctest --test-dir build/release --output-on-failure
```

To select a specific compiler (`gcc` or `clang`), pass `CC` during configure:

```bash
CC=clang cmake -S core -B build/clang-debug -DCMAKE_BUILD_TYPE=Debug
cmake --build build/clang-debug
ctest --test-dir build/clang-debug --output-on-failure
```

### Optional Sanitizers (ASan and UBSan)

Enable AddressSanitizer and UndefinedBehaviorSanitizer with `-DCOMPRESSION_LAB_ENABLE_SANITIZERS=ON` (requires the compiler's sanitizer runtime libraries on the host):

```bash
CC=clang cmake -S core -B build/clang-asan \
  -DCMAKE_BUILD_TYPE=Debug \
  -DCOMPRESSION_LAB_ENABLE_SANITIZERS=ON
cmake --build build/clang-asan
ASAN_OPTIONS=detect_leaks=1 UBSAN_OPTIONS=print_stacktrace=1:halt_on_error=1 \
  ctest --test-dir build/clang-asan --output-on-failure
```

### File CLI

The file CLI supports Linux/POSIX regular files and does not use shell pipelines internally. Paths may contain spaces. `--no-color` is optional before the command. Output is plain text.

```bash
./build/debug/compression-lab compress "entrada.txt" "saida.huf"
./build/debug/compression-lab inspect "saida.huf"
./build/debug/compression-lab verify "saida.huf"
./build/debug/compression-lab decompress "saida.huf" "restaurado.txt"
cmp "entrada.txt" "restaurado.txt"
./build/debug/compression-lab compress --help
```

Compression reads at most 10 MiB. HUF1 input is limited to 10 MiB plus 540 bytes, including externally produced containers. Restored data is limited to 64 MiB. Compression uses an input snapshot, payload workspace and container buffer, bounded by approximately 3 times the input plus 540 bytes. Decompression and verification use a container snapshot plus separate workspace and output buffers, up to approximately 138 MiB at the individual limits, plus overhead. Allocation failures return a resource-limit error.

Existing output paths, including symlinks and aliases, are never overwritten. Use stable, trusted input and destination directories and do not modify input files while they are read. Concurrent hostile ancestor-directory replacement is outside the publication guarantee. A private temporary directory is created in the output directory. Output files are created with permissions no broader than 0600. The completed temporary file is flushed and closed, then published with an atomic no-replace hard link. Handled failures attempt cleanup. This guarantees atomic visibility when the filesystem supports hard links, but does not guarantee crash durability. An error during cleanup after publication can leave a complete destination or temporary directory. If terminal output fails after publication, the complete destination remains in place and the command exits with code 5. Abrupt termination can leave temporary files. `inspect` checks container structure and displays declared CRC and canonical codes. It reports the fixed header and symbol table separately, and total metadata as their sum. `verify` decodes and verifies the CRC without creating an output file. CRC detects accidental corruption and is not authentication.

Exit codes are 0 for success, 2 for usage, 3 for malformed input or integrity failure, 4 for a resource limit, and 5 for I/O or internal errors. Compression can increase file size. Empty input has no defined compression ratio.

Continuous integration in [.github/workflows/native-ci.yml](.github/workflows/native-ci.yml) builds and tests GCC and Clang across `Debug`, `Release`, and sanitizer configurations.

## Roadmap Overview

The native build, CI, histogram, min-heap, Huffman tree, code lengths, canonical codes, bitstream, HUF1 container, CRC-32, and Huffman encoder and decoder are implemented. Remaining codec, backend, and frontend work will be introduced incrementally:

1. **Core & Huffman Lab (P0):** CMake/CTest build, native CI, byte histogram, deterministic min-heap, Huffman tree, code lengths, and canonical codes, bit I/O, `HUF1` container format, CRC32, encoder and decoder (**implemented**), with file CLI, deterministic trace and terminal playback (**implemented**). FastAPI, native adapter, and React/D3.js remain deferred.
2. **Additional Algorithms & Benchmarks (P1):** RLE codec and visualization, `RHF1` hybrid codec, educational LZ77 and sliding-window visualization, reproducible benchmark runner, and dashboard with CSV/JSON export.
3. **Real-World Formats & Hardening (P2):** ZIP/DEFLATE block inspection, PNG filter and IDAT analysis, JPEG baseline stage demonstrations and quality comparisons, reference modern codec comparisons (DEFLATE/zlib, Brotli, Zstandard, LZMA), end-to-end integration/security hardening, and academic documentation.

## Contributing

See [CONTRIBUTING.md](CONTRIBUTING.md) for branching, Conventional Commits, pull request, verification, and authorship attribution guidelines.

## Educational terminal laboratory

The Linux/POSIX CLI includes Brazilian Portuguese lessons using the actual codec
execution. Quote the input to preserve spaces. Input is interpreted as bytes,
so a UTF-8 character can occupy more than one byte. The educational limit is
64 bytes and does not change the file-command limits.

```sh
./build/release/compression-lab demo "ABRACADABRA"
./build/release/compression-lab demo "ABRACADABRA" --step
./build/release/compression-lab demo "ABRACADABRA" --tree
./build/release/compression-lab demo "ABRACADABRA" --decode
./build/release/compression-lab --no-color menu
```

Run `cmake -S core -B build/release -DCMAKE_BUILD_TYPE=Release` and `cmake --build build/release` first. To install for the current user, run `install -Dm755 build/release/compression-lab "$HOME/.local/bin/compression-lab"`. The terminal renderer uses Linux/POSIX and the libc `fopencookie` extension. In step mode, press Enter to advance or `q` to cancel. Redirected step input closes the presentation after 100 ms without input. Each demonstration limits output to 1,024 lines. The menu offers file
operations and examples, including empty, singleton and binary inputs. Control
bytes are escaped. Plain output works without terminal colors.

The greedy construction combines the two lowest weights at each merge, with
deterministic tie-breaking. The construction tree establishes code lengths.
Canonical codes and their decoding tree can assign different bit paths while
preserving those lengths. The payload's useful bit count excludes padding and
metadata. For example, the actual ABRACADABRA payload has 23 useful bits, but
the complete HUF1 file occupies 41 bytes because of its header and symbol table.
CRC32 detects accidental corruption and does not authenticate data. This is an
educational implementation, with no claim of industrial compression performance.
Web interfaces and additional compression algorithms remain future work.

## License

This project is licensed under the [MIT License](LICENSE).

Developed by [vinytacana](https://github.com/vinytacana) and [leo01m](https://github.com/leo01m).
