#define _POSIX_C_SOURCE 200809L
#include "cli.h"
#include "demo.h"
#include "compression_lab/canonical_codes.h"
#include "compression_lab/huf1.h"
#include "compression_lab/huffman_decoder.h"
#include "compression_lab/huffman_encoder.h"
#include "compression_lab/status.h"
#include "compression_lab/version.h"
#include <errno.h>
#include <fcntl.h>
#include <inttypes.h>
#include <stdint.h>
#include <stdlib.h>
#include <string.h>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

#define CLAB_ORIGINAL_LIMIT ((size_t)10u * 1024u * 1024u)
#define CLAB_CONTAINER_LIMIT (CLAB_ORIGINAL_LIMIT + 540u)
#define CLAB_OUTPUT_LIMIT ((size_t)64u * 1024u * 1024u)

static int usage(FILE *out) {
    return fprintf(out,
                   "compression-lab %s\nUsage: compression-lab [--no-color] COMMAND [ARGS]\n"
                   "  compress INPUT OUTPUT\n  decompress INPUT OUTPUT\n  inspect INPUT\n  verify "
                   "INPUT\n"
                   "  demo TEXT [--step] [--tree | --decode]\n  menu\n"
                   "  --help  --version\n",
                   clab_version_string()) < 0
               ? 5
               : 0;
}
static int error(FILE *err, int status, const char *message) {
    (void)fprintf(err, "%s\n", message);
    return status;
}
/* A regular file is copied into a bounded snapshot before processing. */
static int read_file(const char *path, size_t limit, uint8_t **data, size_t *length) {
    int fd = open(path, O_RDONLY | O_NONBLOCK);
    if (fd < 0)
        return 5;
    struct stat st;
    if (fstat(fd, &st) < 0 || !S_ISREG(st.st_mode) || st.st_size < 0) {
        (void)close(fd);
        return 5;
    }
    if ((uintmax_t)st.st_size > limit) {
        (void)close(fd);
        return 4;
    }
    size_t n = (size_t)st.st_size;
    uint8_t *buf = malloc(n ? n : 1);
    if (!buf) {
        (void)close(fd);
        return 4;
    }
    size_t pos = 0;
    while (pos < n) {
        ssize_t amount = read(fd, buf + pos, n - pos);
        if (amount < 0 && errno == EINTR)
            continue;
        if (amount <= 0) {
            free(buf);
            (void)close(fd);
            return 5;
        }
        pos += (size_t)amount;
    }
    uint8_t extra;
    ssize_t tail;
    do {
        tail = read(fd, &extra, 1);
    } while (tail < 0 && errno == EINTR);
    int closed = close(fd);
    if (tail != 0 || closed < 0) {
        free(buf);
        return tail > 0 ? 4 : 5;
    }
    *data = buf;
    *length = n;
    return 0;
}
/* link() atomically refuses an existing destination, including symlinks. */
static int publish(const char *path, const uint8_t *data, size_t n) {
    const char *slash = strrchr(path, '/');
    size_t prefix = slash ? (size_t)(slash - path) + 1u : 0u;
    static const char suffix[] = ".compression-lab.XXXXXX";
    if (prefix > SIZE_MAX - sizeof suffix)
        return 4;
    char *tmp = malloc(prefix + sizeof suffix);
    if (!tmp)
        return 4;
    if (prefix)
        memcpy(tmp, path, prefix);
    memcpy(tmp + prefix, suffix, sizeof suffix);
    if (!mkdtemp(tmp)) {
        free(tmp);
        return 5;
    }
    int dirfd = open(tmp, O_RDONLY | O_NOFOLLOW);
    if (dirfd < 0) {
        (void)rmdir(tmp);
        free(tmp);
        return 5;
    }
    struct stat temporary_stat;
    if (fstat(dirfd, &temporary_stat) != 0 || !S_ISDIR(temporary_stat.st_mode) ||
        temporary_stat.st_uid != geteuid() || (temporary_stat.st_mode & 077u) != 0) {
        (void)close(dirfd);
        (void)rmdir(tmp);
        free(tmp);
        return 5;
    }
    int fd = openat(dirfd, "data", O_WRONLY | O_CREAT | O_EXCL, 0600);
    if (fd < 0) {
        (void)close(dirfd);
        (void)rmdir(tmp);
        free(tmp);
        return 5;
    }
    FILE *f = fdopen(fd, "wb");
    if (!f) {
        (void)close(fd);
        (void)unlinkat(dirfd, "data", 0);
        (void)close(dirfd);
        (void)rmdir(tmp);
        free(tmp);
        return 5;
    }
    int failed = 0;
    if (n && fwrite(data, 1, n, f) != n)
        failed = 1;
    if (fflush(f) != 0)
        failed = 1;
    if (fclose(f) != 0)
        failed = 1;
    int published = 0;
    if (!failed) {
        if (linkat(dirfd, "data", AT_FDCWD, path, 0) != 0)
            failed = 1;
        else
            published = 1;
    }
    if (unlinkat(dirfd, "data", 0) != 0)
        failed = 1;
    if (close(dirfd) != 0)
        failed = 1;
    if (rmdir(tmp) != 0)
        failed = 1;
    free(tmp);
    return failed ? (published ? 6 : 5) : 0;
}
static int status_exit(clab_status_t st) { return (int)clab_status_to_exit_code(st); }
static int inspect(FILE *out, const uint8_t *data, size_t n) {
    clab_huf1_view_t view;
    clab_status_t st = clab_huf1_parse(data, n, CLAB_OUTPUT_LIMIT, &view);
    if (st != CLAB_STATUS_OK)
        return status_exit(st);
    clab_canonical_code_t codes[256];
    if (clab_canonical_codes(view.metadata.lengths, codes) != CLAB_STATUS_OK)
        return 5;
    if (fprintf(out,
                "Format: HUF1\nFlags: 0\nOriginal bytes: %" PRIu64
                "\nContainer bytes: %zu\nFixed header bytes: %u\nSymbol table bytes: %u\nTotal metadata bytes: %zu\nPayload bytes: "
                "%zu\nPayload bits: %" PRIu64 "\nPadding bits: %u\nDeclared CRC32: %08" PRIX32
                "\nStructural validation only; decoded-data CRC not verified.\nCanonical codes:\n",
                view.metadata.original_size, n, CLAB_HUF1_FIXED_HEADER_SIZE,
                (unsigned)view.layout.symbol_count * 2u, view.layout.header_bytes, view.layout.payload_bytes,
                view.metadata.payload_bits, (unsigned)((8u - view.metadata.payload_bits % 8u) % 8u),
                view.metadata.crc32) < 0)
        return 5;
    for (unsigned i = 0; i < 256; i++)
        if (codes[i].length) {
            if (fprintf(out, "0x%02X ", i) < 0)
                return 5;
            for (unsigned j = 0; j < codes[i].length; j++)
                if (fputc((((unsigned)codes[i].bytes[j / 8u] >> (7u - j % 8u)) & 1u) ? '1' : '0',
                          out) == EOF)
                    return 5;
            if (fputc('\n', out) == EOF)
                return 5;
        }
    return 0;
}
static int process(const char *cmd, const char *input, const char *output, FILE *out, FILE *err) {
    int compress = strcmp(cmd, "compress") == 0, inspection = strcmp(cmd, "inspect") == 0;
    int verify = strcmp(cmd, "verify") == 0;
    uint8_t *src = NULL, *workspace = NULL, *dst = NULL;
    size_t n = 0, needed = 0, work = 0, written = 0;
    int rc = read_file(input, compress ? CLAB_ORIGINAL_LIMIT : CLAB_CONTAINER_LIMIT, &src, &n);
    if (rc)
        return error(err, rc, "Unable to read input or input exceeds limit.");
    if (inspection) {
        rc = inspect(out, src, n);
        goto finish;
    }
    clab_status_t st = compress ? clab_huffman_encode_measure(src, n, CLAB_ORIGINAL_LIMIT,
                                                              CLAB_CONTAINER_LIMIT, &needed, &work)
                                : clab_huffman_decode_measure(src, n, CLAB_CONTAINER_LIMIT,
                                                              CLAB_OUTPUT_LIMIT, &needed, &work);
    if (st != CLAB_STATUS_OK) {
        rc = status_exit(st);
        goto finish;
    }
    workspace = malloc(work ? work : 1);
    dst = malloc(needed ? needed : 1);
    if (!workspace || !dst) {
        rc = 4;
        goto finish;
    }
    st = compress ? clab_huffman_encode(src, n, CLAB_ORIGINAL_LIMIT, CLAB_CONTAINER_LIMIT,
                                        workspace, work, dst, needed, &written)
                  : clab_huffman_decode(src, n, CLAB_CONTAINER_LIMIT, CLAB_OUTPUT_LIMIT, workspace,
                                        work, dst, needed, &written);
    if (st != CLAB_STATUS_OK) {
        rc = status_exit(st);
        goto finish;
    }
    if (!verify) {
        rc = publish(output, dst, written);
        if (rc)
            goto finish;
    }
    if (verify) {
        if (fprintf(out, "Verification successful; decoded CRC32 matches.\n") < 0)
            rc = 5;
    } else if (compress) {
        clab_huf1_view_t view;
        if (clab_huf1_parse(dst, written, CLAB_OUTPUT_LIMIT, &view) != CLAB_STATUS_OK) {
            rc = 5;
            goto finish;
        }
        if (fprintf(out,
                    "Original bytes: %zu\nContainer bytes: %zu\nPayload bytes: %zu\nPayload bits: "
                    "%" PRIu64 "\nMetadata bytes: %zu\n",
                    n, written, view.layout.payload_bytes, view.metadata.payload_bits,
                    view.layout.header_bytes) < 0)
            rc = 5;
        if (n == 0) {
            if (fprintf(out, "Compression ratio: N/A\nSpace change: N/A\n") < 0)
                rc = 5;
        } else {
            double ratio = (double)written / (double)n;
            if (fprintf(out, "Compression ratio: %.6f\n%s: %.2f%%\n", ratio,
                        ratio <= 1.0 ? "Space saved" : "Size increase",
                        ratio <= 1.0 ? 100.0 * (1.0 - ratio) : 100.0 * (ratio - 1.0)) < 0)
                rc = 5;
        }
    } else if (fprintf(out, "Restored bytes: %zu\nCRC32 verified.\n", written) < 0)
        rc = 5;
finish:
    free(src);
    free(workspace);
    free(dst);
    if (rc == 6)
        return error(err, 5, "Output was published, but temporary cleanup failed.");
    if (rc)
        return error(err, rc,
                     rc == 3   ? "Malformed container or integrity failure."
                     : rc == 4 ? "Resource limit exceeded."
                               : "File operation or internal error.");
    return 0;
}
int clab_cli_run(int argc, char *const argv[], FILE *out, FILE *err) {
    if (!out || !err)
        return 5;
    if (argc <= 1 || !argv || !argv[1])
        return error(err, 2, "No command or option provided.");
    int i = 1;
    if (strcmp(argv[i], "--no-color") == 0)
        ++i;
    if (i >= argc)
        return error(err, 2, "Unknown or unsupported arguments.");
    const char *cmd = argv[i++];
    if ((!strcmp(cmd, "--help") || !strcmp(cmd, "-h")) && i == argc)
        return usage(out);
    if ((!strcmp(cmd, "--version") || !strcmp(cmd, "-V")) && i == argc)
      return fprintf(out, "compression-lab %s\n", clab_version_string()) < 0
                 ? 5
                 : 0;
    if (!strcmp(cmd, "menu")) {
      if (i + 1 == argc && !strcmp(argv[i], "--help"))
        return fprintf(out, "Uso: compression-lab menu\n") < 0 ? 5 : 0;
      if (i != argc)
        return error(err, 2, "Unknown or unsupported arguments.");
      return clab_menu(stdin, out, err, process);
    }
    if (!strcmp(cmd, "demo")) {
      if (i + 1 == argc && !strcmp(argv[i], "--help"))
        return fprintf(out, "Uso: compression-lab demo [--] TEXTO [--step] "
                            "[--tree | --decode]\n") < 0
                   ? 5
                   : 0;
      if (i < argc && !strcmp(argv[i], "--"))
        i++;
      else if (i < argc && argv[i][0] == '-')
        return error(err, 2, "Unknown or unsupported arguments.");
      if (i >= argc)
        return error(err, 2, "Missing demo input.");
      const char *text = argv[i++];
      int step = 0, mode = 0;
      while (i < argc) {
        if (!strcmp(argv[i], "--step") && !step)
          step = 1;
        else if (!strcmp(argv[i], "--tree") && !mode)
          mode = 1;
        else if (!strcmp(argv[i], "--decode") && !mode)
          mode = 2;
        else
          return error(err, 2, "Unknown or unsupported arguments.");
        i++;
      }
      size_t n = strlen(text);
      if (n > 64)
        return error(err, 4, "Educational input exceeds 64 bytes.");
      int result = clab_demo((const uint8_t *)text, n, step, mode, out, stdin);
      return (result == 6 || result == 7) ? 0 : result;
    }
    int iscompress = !strcmp(cmd, "compress"),
        isdecompress = !strcmp(cmd, "decompress");
    int one = !strcmp(cmd, "inspect") || !strcmp(cmd, "verify");
    if ((iscompress || isdecompress || one) && i + 1 == argc && !strcmp(argv[i], "--help"))
        return fprintf(out, "Usage: compression-lab %s INPUT%s\n", cmd, one ? "" : " OUTPUT") < 0
                   ? 5
                   : 0;
    if ((iscompress || isdecompress) && i + 2 == argc)
        return process(cmd, argv[i], argv[i + 1], out, err);
    if (one && i + 1 == argc)
        return process(cmd, argv[i], NULL, out, err);
    return error(err, 2, "Unknown or unsupported arguments.");
}
