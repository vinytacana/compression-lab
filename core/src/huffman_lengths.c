#include "compression_lab/huffman_lengths.h"

#include <stdbool.h>
#include <string.h>

typedef struct traversal_item {
    uint16_t id;
    uint16_t depth;
} traversal_item_t;

clab_status_t clab_huffman_lengths(const clab_huffman_tree_t *tree,
                                  uint8_t lengths[256])
{
    if (tree == NULL || lengths == NULL) return CLAB_STATUS_INVALID_ARGUMENT;

    uint8_t result[256] = {0};
    if (tree->node_count == 0) {
        if (tree->merge_count != 0 || tree->root != CLAB_HUFFMAN_INVALID_NODE)
            return CLAB_STATUS_MALFORMED_INPUT;
        memcpy(lengths, result, sizeof(result));
        return CLAB_STATUS_OK;
    }
    if (tree->node_count > CLAB_HUFFMAN_MAX_NODES || tree->root >= tree->node_count)
        return CLAB_STATUS_MALFORMED_INPUT;

    bool seen[CLAB_HUFFMAN_MAX_NODES] = {false};
    traversal_item_t stack[CLAB_HUFFMAN_MAX_NODES];
    size_t pending = 0, visited = 0, leaves = 0, internal = 0;
    seen[tree->root] = true;
    stack[pending++] = (traversal_item_t){tree->root, 0};

    while (pending != 0) {
        traversal_item_t item = stack[--pending];
        const clab_huffman_node_t *node = &tree->nodes[item.id];
        ++visited;
        bool left_missing = node->left == CLAB_HUFFMAN_INVALID_NODE;
        bool right_missing = node->right == CLAB_HUFFMAN_INVALID_NODE;
        if (left_missing && right_missing) {
            if (result[node->min_symbol] != 0 || item.depth > 255)
                return CLAB_STATUS_MALFORMED_INPUT;
            result[node->min_symbol] = item.depth == 0 ? 1 : (uint8_t)item.depth;
            ++leaves;
            continue;
        }
        if (left_missing || right_missing || item.depth >= 255 ||
            node->left >= tree->node_count || node->right >= tree->node_count ||
            seen[node->left] || seen[node->right] || node->left == node->right)
            return CLAB_STATUS_MALFORMED_INPUT;
        seen[node->left] = true;
        seen[node->right] = true;
        stack[pending++] = (traversal_item_t){node->left, (uint16_t)(item.depth + 1)};
        stack[pending++] = (traversal_item_t){node->right, (uint16_t)(item.depth + 1)};
        ++internal;
    }
    if (visited != tree->node_count || internal != tree->merge_count ||
        leaves != internal + 1 || leaves > 256)
        return CLAB_STATUS_MALFORMED_INPUT;
    memcpy(lengths, result, sizeof(result));
    return CLAB_STATUS_OK;
}
