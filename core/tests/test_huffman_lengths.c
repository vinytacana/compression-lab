#include "compression_lab/huffman_lengths.h"
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static int complete(const uint8_t lengths[256])
{
    unsigned counts[256] = {0};
    unsigned slots = 1;
    for (size_t i = 0; i < 256; ++i) ++counts[lengths[i]];
    for (size_t depth = 1; depth <= 255; ++depth) {
        slots *= 2;
        if (counts[depth] > slots) return 0;
        slots -= counts[depth];
        if (slots > 256) return 0;
    }
    return slots == 0;
}

static int rejected(const clab_huffman_tree_t *tree)
{
    uint8_t output[256], original[256];
    memset(output, 0xa5, sizeof(output));
    memcpy(original, output, sizeof(output));
    return clab_huffman_lengths(tree, output) == CLAB_STATUS_MALFORMED_INPUT &&
           memcmp(output, original, sizeof(output)) == 0;
}

int main(void)
{
    clab_histogram_t h;
    clab_huffman_tree_t tree, bad;
    uint8_t lengths[256], again[256];
    uint32_t seed = 12345;
    CHECK(clab_histogram_init(&h) == CLAB_STATUS_OK);
    CHECK(clab_huffman_tree_build(&h, &tree) == CLAB_STATUS_OK);
    memset(lengths, 7, sizeof(lengths));
    CHECK(clab_huffman_lengths(NULL, lengths) == CLAB_STATUS_INVALID_ARGUMENT && lengths[0] == 7);
    CHECK(clab_huffman_lengths(&tree, NULL) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_huffman_lengths(&tree, lengths) == CLAB_STATUS_OK);
    for (size_t i = 0; i < 256; ++i) CHECK(lengths[i] == 0);
    CHECK(clab_histogram_update(&h, (const uint8_t *)"A", 1) == CLAB_STATUS_OK);
    CHECK(clab_huffman_tree_build(&h, &tree) == CLAB_STATUS_OK);
    CHECK(clab_huffman_lengths(&tree, lengths) == CLAB_STATUS_OK && lengths['A'] == 1);
    CHECK(clab_histogram_update(&h, (const uint8_t *)"B", 1) == CLAB_STATUS_OK);
    CHECK(clab_huffman_tree_build(&h, &tree) == CLAB_STATUS_OK);
    CHECK(clab_huffman_lengths(&tree, lengths) == CLAB_STATUS_OK && lengths['A'] == 1 && lengths['B'] == 1 && complete(lengths));
    CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
    CHECK(clab_histogram_update(&h, (const uint8_t *)"ABRACADABRA", 11) == CLAB_STATUS_OK);
    CHECK(clab_huffman_tree_build(&h, &tree) == CLAB_STATUS_OK);
    CHECK(clab_huffman_lengths(&tree, lengths) == CLAB_STATUS_OK);
    CHECK(lengths['A'] == 1 && lengths['B'] == 3 && lengths['C'] == 4 && lengths['D'] == 4 && lengths['R'] == 2);
    CHECK(5 * lengths['A'] + 2 * lengths['B'] + lengths['C'] + lengths['D'] + 2 * lengths['R'] == 23);
    CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
    const uint64_t values[] = {40, 25, 20, 10, 5};
    for (size_t i = 0; i < 5; ++i) { h.frequencies[i] = values[i]; h.total += values[i]; ++h.distinct; }
    CHECK(clab_huffman_tree_build(&h, &tree) == CLAB_STATUS_OK);
    CHECK(clab_huffman_lengths(&tree, lengths) == CLAB_STATUS_OK);
    uint64_t weighted = 0;
    for (size_t i = 0; i < 5; ++i) weighted += values[i] * lengths[i];
    CHECK(weighted == 210 && complete(lengths));
    CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
    for (size_t i = 0; i < 256; ++i) h.frequencies[i] = 1;
    h.total = 256; h.distinct = 256;
    CHECK(clab_huffman_tree_build(&h, &tree) == CLAB_STATUS_OK);
    CHECK(clab_huffman_lengths(&tree, lengths) == CLAB_STATUS_OK && complete(lengths));
    for (size_t i = 0; i < 256; ++i) CHECK(lengths[i] == 8);
    bad = tree; bad.root = CLAB_HUFFMAN_INVALID_NODE; CHECK(rejected(&bad));
    bad = tree; bad.node_count = 512; CHECK(rejected(&bad));
    bad = tree; bad.node_count = 0; CHECK(rejected(&bad));
    bad = tree; bad.merge_count--; CHECK(rejected(&bad));
    bad = tree; bad.nodes[bad.root].left = 511; CHECK(rejected(&bad));
    bad = tree; bad.nodes[bad.root].left = bad.root; CHECK(rejected(&bad));
    bad = tree; bad.nodes[bad.root].left = bad.nodes[bad.root].right; CHECK(rejected(&bad));
    bad = tree; bad.nodes[bad.root].left = CLAB_HUFFMAN_INVALID_NODE; CHECK(rejected(&bad));
    bad = tree; bad.nodes[1].min_symbol = bad.nodes[0].min_symbol; CHECK(rejected(&bad));
    bad = tree; bad.nodes[bad.root].left = 0; CHECK(rejected(&bad));

    /* A valid three-node tree has two additional unreachable leaves. */
    memset(&bad, 0, sizeof(bad));
    bad.node_count = 5;
    bad.merge_count = 1;
    bad.root = 0;
    for (size_t i = 0; i < 5; ++i) {
        bad.nodes[i].left = CLAB_HUFFMAN_INVALID_NODE;
        bad.nodes[i].right = CLAB_HUFFMAN_INVALID_NODE;
        bad.nodes[i].min_symbol = (uint8_t)i;
    }
    bad.nodes[0].left = 1;
    bad.nodes[0].right = 2;
    CHECK(rejected(&bad));

    /* A full comb has 511 nodes and depth 255; weights are intentionally unused. */
    memset(&tree, 0, sizeof(tree));
    tree.node_count = 511; tree.merge_count = 255; tree.root = 0;
    for (size_t i = 0; i < 255; ++i) {
        tree.nodes[i].left = (uint16_t)(255 + i);
        tree.nodes[i].right = (uint16_t)(i == 254 ? 510 : i + 1);
        tree.nodes[255 + i].left = CLAB_HUFFMAN_INVALID_NODE;
        tree.nodes[255 + i].right = CLAB_HUFFMAN_INVALID_NODE;
        tree.nodes[255 + i].min_symbol = (uint8_t)i;
    }
    tree.nodes[510].left = CLAB_HUFFMAN_INVALID_NODE;
    tree.nodes[510].right = CLAB_HUFFMAN_INVALID_NODE;
    tree.nodes[510].min_symbol = 255;
    CHECK(clab_huffman_lengths(&tree, lengths) == CLAB_STATUS_OK && complete(lengths));
    CHECK(lengths[0] == 1 && lengths[254] == 255 && lengths[255] == 255);
    CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
    h.frequencies[0] = UINT64_MAX - 2; h.frequencies[1] = 1; h.frequencies[2] = 1;
    h.total = UINT64_MAX; h.distinct = 3;
    CHECK(clab_huffman_tree_build(&h, &tree) == CLAB_STATUS_OK);
    CHECK(clab_huffman_lengths(&tree, lengths) == CLAB_STATUS_OK && complete(lengths));

    for (size_t trial = 0; trial < 200; ++trial) {
        CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
        for (size_t i = 0; i < 256; ++i) {
            seed = seed * 1664525U + 1013904223U;
            h.frequencies[i] = (seed >> 24) % 7;
            h.total += h.frequencies[i];
            if (h.frequencies[i]) ++h.distinct;
        }
        CHECK(clab_huffman_tree_build(&h, &tree) == CLAB_STATUS_OK);
        CHECK(clab_huffman_lengths(&tree, lengths) == CLAB_STATUS_OK);
        CHECK(clab_huffman_lengths(&tree, again) == CLAB_STATUS_OK && memcmp(lengths, again, 256) == 0);
        CHECK(complete(lengths));
        uint64_t path_cost = 0, merge_cost = 0;
        for (size_t i = 0; i < 256; ++i) {
            CHECK((lengths[i] != 0) == (h.frequencies[i] != 0));
            path_cost += h.frequencies[i] * lengths[i];
        }
        for (size_t i = 0; i < tree.node_count; ++i)
            if (tree.nodes[i].left != CLAB_HUFFMAN_INVALID_NODE) merge_cost += tree.nodes[i].weight;
        CHECK(path_cost == merge_cost);
    }
    return 0;
}
