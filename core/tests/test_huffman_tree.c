#include "compression_lab/huffman_tree.h"
#include <stdio.h>
#include <string.h>

#define CHECK(x) do { if (!(x)) { fprintf(stderr, "line %d: %s\n", __LINE__, #x); return 1; } } while (0)

static uint64_t optimal(uint64_t *weights, size_t n)
{
    if (n < 2) return 0;
    uint64_t best = UINT64_MAX;
    for (size_t i = 0; i < n; ++i) {
        for (size_t j = i + 1; j < n; ++j) {
            uint64_t next[6];
            size_t k = 0;
            for (size_t p = 0; p < n; ++p)
                if (p != i && p != j) next[k++] = weights[p];
            uint64_t merged = weights[i] + weights[j];
            next[k++] = merged;
            uint64_t cost = merged + optimal(next, k);
            if (cost < best) best = cost;
        }
    }
    return best;
}

static int verify(const clab_histogram_t *h, const clab_huffman_tree_t *t)
{
    if (h->distinct == 0)
        return t->node_count == 0 && t->merge_count == 0 && t->root == CLAB_HUFFMAN_INVALID_NODE;
    if (t->node_count != 2 * h->distinct - 1 || t->merge_count != h->distinct - 1 ||
        t->root != t->node_count - 1 || t->nodes[t->root].weight != h->total) return 0;
    size_t leaf = 0;
    for (size_t symbol = 0; symbol < 256; ++symbol) {
        if (!h->frequencies[symbol]) continue;
        clab_huffman_node_t node = t->nodes[leaf];
        if (node.creation_id != leaf || node.min_symbol != symbol ||
            node.weight != h->frequencies[symbol] || node.left != CLAB_HUFFMAN_INVALID_NODE ||
            node.right != CLAB_HUFFMAN_INVALID_NODE) return 0;
        ++leaf;
    }
    for (size_t i = leaf; i < t->node_count; ++i) {
        clab_huffman_node_t node = t->nodes[i];
        if (node.creation_id != i || node.left >= i || node.right >= i || node.left == node.right) return 0;
        clab_huffman_node_t l = t->nodes[node.left], r = t->nodes[node.right];
        if (l.weight > UINT64_MAX - r.weight || node.weight != l.weight + r.weight ||
            node.min_symbol != (l.min_symbol < r.min_symbol ? l.min_symbol : r.min_symbol)) return 0;
    }
    return 1;
}

static uint64_t cost(const clab_huffman_tree_t *tree)
{
    uint64_t sum = 0;
    for (size_t i = 0; i < tree->node_count; ++i)
        if (tree->nodes[i].left != CLAB_HUFFMAN_INVALID_NODE) sum += tree->nodes[i].weight;
    return sum;
}

int main(void)
{
    clab_histogram_t h;
    clab_huffman_tree_t t, repeat;
    unsigned char before[sizeof(t)];
    uint32_t seed = 87654321;
    CHECK(clab_histogram_init(&h) == CLAB_STATUS_OK);
    CHECK(clab_huffman_tree_build(NULL, &t) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_huffman_tree_build(&h, NULL) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(clab_huffman_tree_build(&h, &t) == CLAB_STATUS_OK && verify(&h, &t));
    CHECK(clab_histogram_update(&h, (const uint8_t *)"A", 1) == CLAB_STATUS_OK);
    CHECK(clab_huffman_tree_build(&h, &t) == CLAB_STATUS_OK && verify(&h, &t));
    CHECK(clab_histogram_update(&h, (const uint8_t *)"B", 1) == CLAB_STATUS_OK);
    CHECK(clab_huffman_tree_build(&h, &t) == CLAB_STATUS_OK && verify(&h, &t));
    CHECK(t.nodes[t.root].left == 0 && t.nodes[t.root].right == 1);
    CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
    CHECK(clab_histogram_update(&h, (const uint8_t *)"ABRACADABRA", 11) == CLAB_STATUS_OK);
    CHECK(clab_huffman_tree_build(&h, &t) == CLAB_STATUS_OK && verify(&h, &t) && cost(&t) == 23);
    CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
    const uint64_t values[] = {40, 25, 20, 10, 5};
    for (size_t i = 0; i < 5; ++i) { h.frequencies[i] = values[i]; h.total += values[i]; ++h.distinct; }
    CHECK(clab_huffman_tree_build(&h, &t) == CLAB_STATUS_OK && verify(&h, &t) && cost(&t) == 210);
    CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
    for (size_t i = 0; i < 256; ++i) h.frequencies[i] = 1;
    h.total = 256; h.distinct = 256;
    CHECK(clab_huffman_tree_build(&h, &t) == CLAB_STATUS_OK && verify(&h, &t));
    CHECK(clab_huffman_tree_build(&h, &repeat) == CLAB_STATUS_OK);
    for (size_t i = 0; i < t.node_count; ++i)
        CHECK(t.nodes[i].left == repeat.nodes[i].left && t.nodes[i].right == repeat.nodes[i].right);
    CHECK(t.nodes[256].left == 0 && t.nodes[256].right == 1);
    memcpy(before, &t, sizeof(t));
    h.total = 255;
    CHECK(clab_huffman_tree_build(&h, &t) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(memcmp(&t, before, sizeof(t)) == 0);
    h.total = 256; h.distinct = 255;
    CHECK(clab_huffman_tree_build(&h, &t) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(memcmp(&t, before, sizeof(t)) == 0);
    CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
    h.frequencies[0] = UINT64_MAX; h.frequencies[1] = 1; h.total = UINT64_MAX; h.distinct = 2;
    CHECK(clab_huffman_tree_build(&h, &t) == CLAB_STATUS_INVALID_ARGUMENT);
    CHECK(memcmp(&t, before, sizeof(t)) == 0);
    h.frequencies[0] = UINT64_MAX - 2; h.frequencies[1] = 1; h.frequencies[2] = 1; h.distinct = 3;
    CHECK(clab_huffman_tree_build(&h, &t) == CLAB_STATUS_OK && verify(&h, &t));
    for (size_t trial = 0; trial < 100; ++trial) {
        uint64_t weights[6];
        CHECK(clab_histogram_reset(&h) == CLAB_STATUS_OK);
        size_t n = 2 + trial % 5;
        for (size_t i = 0; i < n; ++i) {
            seed = seed * 1664525U + 1013904223U;
            weights[i] = 1 + (seed >> 24) % 12;
            h.frequencies[i] = weights[i]; h.total += weights[i]; ++h.distinct;
        }
        CHECK(clab_huffman_tree_build(&h, &t) == CLAB_STATUS_OK && verify(&h, &t));
        CHECK(cost(&t) == optimal(weights, n));
    }
    return 0;
}
