#ifndef TREE_PATH_UTILS_H_INCLUDED
#define TREE_PATH_UTILS_H_INCLUDED

#include "tree_info.h"
#include "error_handler.h"
#include "../StackDead-main/stack.h"

tree_node_t* tree_find_by_hash_value(const tree_t* tree, const char* value);

error_code tree_build_path_to_root(tree_node_t* node, const tree_t* tree, stack_t* path_stack);

error_code tree_print_path_as_phrase(tree_node_t* node, const tree_t* tree);

error_code tree_compare_paths_and_print(tree_node_t* node1, tree_node_t* node2, const tree_t* tree);

#endif

