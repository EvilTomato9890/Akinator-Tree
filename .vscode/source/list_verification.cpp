/*
 * list_verification.cpp
 *
 * This translation unit implements verification and diagnostic dumping for
 * the array based list.  Verification checks the structural integrity
 * of the list and attempts to detect corruption such as broken links or
 * invalid node states.  Dumping functions produce both text and
 * Graphviz outputs to assist with visualising the current state of
 * the list.
 */

#include "list_data.h"
#include "logger.h"
#include "error_handler.h"
#include "asserts.h"
#include "list_constants.h"

#include <cstdio>
#include <cstdlib>
#include <vector>
#include <string>

/* Forward declarations */
static void list_dump_graphviz(list_t* list, const char* filename);
static void list_dump_text(list_t* list, ver_info_t ver_info, int dump_cnt);

//------------------------------------------------------------------------------

error_code list_verify(list_t* list, ver_info_t ver_info, bool is_visual_dump) {
    HARD_ASSERT(list != nullptr, "list is nullptr");

    error_code err = ERROR_NO;
    if (list->arr == nullptr) {
        LOGGER_ERROR("list_verify: arr is nullptr");
        err |= ERROR_NULL_ARG;
        list_dump(list, ver_info, false);
        return err;
    }
    // Check that size does not exceed capacity
    if (list->size > list->capacity) {
        LOGGER_ERROR("list_verify: size (%lu) exceeds capacity (%lu)",
                     list->size, list->capacity);
        err |= ERROR_BIG_SIZE;
    }
    // Check canaries in debug builds
    ON_DEBUG({
        if (list->arr[0].val != CANARY_NUM || list->arr[list->capacity].val != CANARY_NUM) {
            LOGGER_ERROR("list_verify: canary value corrupted");
            err |= ERROR_CANARY;
            list_dump(list, ver_info, is_visual_dump);
            return err;
        }
    })
    // Track which indices have been visited
    std::vector<bool> visited(list->capacity, false);
    // Traverse active nodes starting from head
    size_t current = static_cast<size_t>(list->head);
    size_t steps   = 0;
    while (current < list->capacity && current != 0 && !visited[current]) {
        visited[current] = true;
        size_t next = static_cast<size_t>(list->arr[current].next);
        // Validate next pointer
        if (next >= list->capacity) {
            LOGGER_ERROR("list_verify: next pointer %lu out of bounds at index %lu", next, current);
            err |= ERROR_INVALID_STRUCTURE;
            break;
        }
        // Validate backward pointer
        if (list->arr[next].prev != static_cast<int>(current)) {
            LOGGER_ERROR("list_verify: prev pointer mismatch between %lu and %lu", next, current);
            err |= ERROR_INVALID_STRUCTURE;
        }
        current = next;
        if (++steps > list->capacity) {
            LOGGER_ERROR("list_verify: detected loop in active list");
            err |= ERROR_INVALID_STRUCTURE;
            break;
        }
    }
    // Traverse free list and mark visited nodes
    int free_cur = list->free_head;
    while (free_cur != -1 && static_cast<size_t>(free_cur) < list->capacity) {
        if (!list_node_is_free(&list->arr[free_cur])) {
            LOGGER_ERROR("list_verify: node %d in free list is not marked free", free_cur);
            err |= ERROR_NON_ZERO_ELEM;
        }
        visited[static_cast<size_t>(free_cur)] = true;
        free_cur = list->arr[free_cur].next;
    }
    // Check for any indices that were missed
    for (size_t i = 1; i < list->capacity; ++i) {
        if (!visited[i]) {
            LOGGER_ERROR("list_verify: element %lu was neither in active nor free list", i);
            err |= ERROR_MISSED_ELEM;
        }
    }
    // Always create a dump to aid debugging
    list_dump(list, ver_info, is_visual_dump);
    return err;
}

/*
 * Entry point for dumping the current state of the list.  Generates a
 * Graphviz `.dot` and `.svg` file and emits minimal text output.  The
 * dump counter is static to ensure unique file names across multiple
 * invocations.
 */
error_code list_dump(list_t* list, ver_info_t ver_info, bool is_visual_dump) {
    HARD_ASSERT(list != nullptr, "list is nullptr");
    HARD_ASSERT(list->arr != nullptr, "list->arr is nullptr");
    static int dump_cnt = 0;
    // Ensure dumps directory exists
    system("mkdir -p dumps");
    char base_name[256];
    snprintf(base_name, sizeof(base_name), "dumps/dump_%d", dump_cnt);
    // Generate Graphviz and text dumps
    if (is_visual_dump) {
        list_dump_graphviz(list, base_name);
    }
    list_dump_text(list, ver_info, dump_cnt);
    LOGGER_INFO("Created list dump: %s.svg", base_name);
    dump_cnt++;
    return ERROR_NO;
}

/*
 * Create a Graphviz representation of the current list structure.  The
 * resulting `.dot` and `.svg` files allow the user to visualise the
 * relationships between nodes, free list chains and sentinel pointers.
 */
static void list_dump_graphviz(list_t* list, const char* filename) {
    HARD_ASSERT(list != nullptr, "list is nullptr");
    HARD_ASSERT(filename != nullptr, "filename is nullptr");
    char dot_file[256];
    char svg_file[256];
    snprintf(dot_file, sizeof(dot_file), "%s.dot", filename);
    snprintf(svg_file, sizeof(svg_file), "%s.svg", filename);
    FILE* fp = fopen(dot_file, "w");
    if (!fp) {
        LOGGER_ERROR("list_dump_graphviz: failed to open %s", dot_file);
        return;
    }
    size_t cap = list->capacity;
    // Begin graph
    fprintf(fp, "digraph G {\n");
    fprintf(fp, "    orientation=LR;\n");
    fprintf(fp, "    rankdir=LR;\n");
    fprintf(fp, "    node [shape=rect, style=\"rounded,filled\", fontsize=12];\n");
    // Create node definitions
    for (size_t i = 0; i < cap; ++i) {
        const node_t& node = list->arr[i];
        const char* fill = "lightgray";
        const char* border = "black";
        // Colour coding for different node states
        if (i == 0) {
            fill = "lightblue"; // sentinel
        } else if (list_node_is_free(&node)) {
            fill = "lightcoral"; // free node
        } else {
            fill = "lightgreen"; // occupied node
        }
        // Highlight special pointers
        if (i == static_cast<size_t>(list->arr[0].next)) {
            border = "blue"; // head
        } else if (i == static_cast<size_t>(list->arr[0].prev)) {
            border = "orange"; // tail
        } else if (i == static_cast<size_t>(list->free_head)) {
            border = "green"; // free head
        }
        fprintf(fp,
            "    node%lu [fillcolor=%s, color=%s, penwidth=3, label=\"index: %lu\\nnext: %d\\nvalue: %g\\nprev: %d\"];\n",
            i, fill, border, i, node.next, node.val, node.prev);
    }
    // Invisible edges to align nodes
    fprintf(fp, "    { rank=same; ");
    for (size_t i = 0; i < cap; ++i) {
        fprintf(fp, "node%lu%s", i, i + 1 < cap ? " -> " : "");
    }
    fprintf(fp, " [style=invis, weight=100]; }\n");
    // Draw next pointers (active chain)
    for (size_t i = 0; i < cap; ++i) {
        const node_t& node = list->arr[i];
        int next = node.next;
        if (next > 0 && static_cast<size_t>(next) < cap) {
            bool broken = (list->arr[next].prev != static_cast<int>(i));
            fprintf(fp, "    node%lu -> node%d [color=%s%s];\n",
                    i, next, broken ? "red" : "green", broken ? ", penwidth=3" : "");
        }
    }
    // Draw prev pointers (dashed blue)
    for (size_t i = 0; i < cap; ++i) {
        const node_t& node = list->arr[i];
        int prev = node.prev;
        if (prev > 0 && static_cast<size_t>(prev) < cap) {
            fprintf(fp, "    node%lu -> node%d [color=blue, style=dashed];\n", i, prev);
        }
    }
    // Draw free list (dotted gray)
    int free_cur = list->free_head;
    while (free_cur != -1 && static_cast<size_t>(free_cur) < cap) {
        int next = list->arr[free_cur].next;
        if (next != -1 && static_cast<size_t>(next) < cap) {
            fprintf(fp, "    node%d -> node%d [color=gray, style=dotted];\n", free_cur, next);
        }
        free_cur = next;
    }
    // Special nodes representing head, tail and free head
    fprintf(fp, "    null_elem [shape=ellipse, fillcolor=lightgray, style=filled, label=\"NULL\"];\n");
    fprintf(fp, "    null_elem -> node0 [color=brown];\n");
    fprintf(fp, "    free_head [shape=ellipse, fillcolor=lightgray, style=filled, label=\"Free Head\"];\n");
    fprintf(fp, "    free_head -> node%d [color=green];\n", list->free_head);
    fprintf(fp, "    list_head [shape=ellipse, fillcolor=lightblue, style=filled, label=\"List Head\"];\n");
    fprintf(fp, "    list_head -> node%d [color=blue];\n", list->arr[0].next);
    fprintf(fp, "    list_tail [shape=ellipse, fillcolor=orange, style=filled, label=\"List Tail\"];\n");
    fprintf(fp, "    list_tail -> node%d [color=orange];\n", list->arr[0].prev);
    fprintf(fp, "}\n");
    fclose(fp);
    // Convert .dot file to .svg using Graphviz if available
    char cmd[512];
    snprintf(cmd, sizeof(cmd), "dot -Tsvg \"%s\" -o \"%s\"", dot_file, svg_file);
    int res = system(cmd);
    if (res != 0) {
        LOGGER_WARNING("list_dump_graphviz: Graphviz conversion failed");
    }
}

/*
 * Placeholder for text based dumps.  Currently unused, but left here
 * to facilitate future extensions such as printing a human readable
 * representation of the list or logging to a dedicated file.
 */
static void list_dump_text(list_t* /*list*/, ver_info_t /*ver_info*/, int /*dump_cnt*/) {
    // Intentionally left blank.  Graphviz dumps provide the primary
    // diagnostic output.  Implement this function if textual dumps are
    // desired in the future.
}