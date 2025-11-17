#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "logger.h"
#include "error_handler.h"
#include "tree_operations.h"
#include "tree_verification.h"
#include "akinator.h"
#include "asserts.h"
#include "tree_path_utils.h"
#include "../StackDead-main/stack.h"

static error_code test_build_tree(tree_t* tree) {
    HARD_ASSERT(tree != nullptr, "tree is nullptr");
    
    LOGGER_DEBUG("test_build_tree: started");
    error_code error = ERROR_NO;
    
    tree_node_t* root = tree_init_root(tree, "common");
    HARD_ASSERT(root != nullptr, "tree_init_root failed");
    if (!root) {
        LOGGER_ERROR("test_build_tree: failed to create root");
        return ERROR_INSERT_FAIL;
    }
    
    tree_node_t* left = tree_insert_left(tree, root, "domestic");
    tree_node_t* right = tree_insert_right(tree, root, "wild");
    HARD_ASSERT(left != nullptr, "tree_insert_left failed");
    HARD_ASSERT(right != nullptr, "tree_insert_right failed");
    if (!left || !right) {
        LOGGER_ERROR("test_build_tree: failed to create children");
        return ERROR_INSERT_FAIL;
    }
    
    tree_node_t* small_domestic = tree_insert_left(tree, left, "small");
    tree_node_t* large_domestic = tree_insert_right(tree, left, "large");
    HARD_ASSERT(small_domestic != nullptr, "tree_insert_left failed for small_domestic");
    HARD_ASSERT(large_domestic != nullptr, "tree_insert_right failed for large_domestic");
    if (!small_domestic || !large_domestic) {
        LOGGER_ERROR("test_build_tree: failed to create intermediate domestic nodes");
        return ERROR_INSERT_FAIL;
    }
    
    tree_node_t* small_wild = tree_insert_left(tree, right, "small");
    tree_node_t* large_wild = tree_insert_right(tree, right, "large");
    HARD_ASSERT(small_wild != nullptr, "tree_insert_left failed for small_wild");
    HARD_ASSERT(large_wild != nullptr, "tree_insert_right failed for large_wild");
    if (!small_wild || !large_wild) {
        LOGGER_ERROR("test_build_tree: failed to create intermediate wild nodes");
        return ERROR_INSERT_FAIL;
    }
    
    tree_node_t* cat = tree_insert_left(tree, small_domestic, "Cat");
    tree_node_t* hamster = tree_insert_right(tree, small_domestic, "Hamster");
    tree_node_t* dog = tree_insert_left(tree, large_domestic, "Dog");
    tree_node_t* horse = tree_insert_right(tree, large_domestic, "Horse");
    
    tree_node_t* fox = tree_insert_left(tree, small_wild, "Fox");
    tree_node_t* rabbit = tree_insert_right(tree, small_wild, "Rabbit");
    tree_node_t* wolf = tree_insert_left(tree, large_wild, "Wolf");
    tree_node_t* bear = tree_insert_right(tree, large_wild, "Bear");
    
    HARD_ASSERT(cat != nullptr, "tree_insert_left failed for cat");
    HARD_ASSERT(hamster != nullptr, "tree_insert_right failed for hamster");
    HARD_ASSERT(dog != nullptr, "tree_insert_left failed for dog");
    HARD_ASSERT(horse != nullptr, "tree_insert_right failed for horse");
    HARD_ASSERT(fox != nullptr, "tree_insert_left failed for fox");
    HARD_ASSERT(rabbit != nullptr, "tree_insert_right failed for rabbit");
    HARD_ASSERT(wolf != nullptr, "tree_insert_left failed for wolf");
    HARD_ASSERT(bear != nullptr, "tree_insert_right failed for bear");
    
    if (!cat || !hamster || !dog || !horse || !fox || !rabbit || !wolf || !bear) {
        LOGGER_ERROR("test_build_tree: failed to create leaf nodes");
        return ERROR_INSERT_FAIL;
    }
    
    LOGGER_DEBUG("test_build_tree: successfully built tree with %zu nodes", tree->size);
    return error;
}

static error_code test_write_read_tree(const tree_t* original_tree) {
    HARD_ASSERT(original_tree != nullptr, "original_tree is nullptr");
    
    LOGGER_DEBUG("test_write_read_tree: started");
    const char* test_filename = "test_tree_io.txt";
    
    error_code error = tree_write_to_file(original_tree, test_filename);
    if (error != ERROR_NO) {
        LOGGER_ERROR("test_write_read_tree: failed to write tree, error=%lu", error);
        return error;
    }
    LOGGER_DEBUG("test_write_read_tree: tree written successfully");
    
    tree_t read_tree = {};
    error = tree_init(&read_tree ON_DEBUG(, VER_INIT));
    if (error != ERROR_NO) {
        LOGGER_ERROR("test_write_read_tree: tree_init failed, error=%lu", error);
        return error;
    }
    ON_DEBUG({
        read_tree.dump_file = original_tree->dump_file;
    })
    error = tree_read_from_file(&read_tree, test_filename);
    if (error != ERROR_NO) {
        LOGGER_ERROR("test_write_read_tree: failed to read tree, error=%lu", error);
        tree_destroy(&read_tree);
        return error;
    }
    
    HARD_ASSERT(read_tree.size == original_tree->size, "tree sizes don't match");
    if (read_tree.size != original_tree->size) {
        LOGGER_ERROR("test_write_read_tree: size mismatch: original=%zu, read=%zu", 
                     original_tree->size, read_tree.size);
        tree_destroy(&read_tree);
        return ERROR_INVALID_STRUCTURE;
    }
    
    LOGGER_DEBUG("test_write_read_tree: tree read successfully, size=%zu", read_tree.size);
    ON_DEBUG({
        tree_dump(&read_tree, VER_INIT, true, "After reading from file in test");
    })
    tree_destroy(&read_tree);
    return ERROR_NO;
}

static error_code test_find_by_hash(const tree_t* tree) {
    HARD_ASSERT(tree != nullptr, "tree is nullptr");
    
    LOGGER_DEBUG("test_find_by_hash: started");
    
    const char* test_values[] = {"Cat", "Dog", "Fox", "Wolf", "nonexistent"};
    size_t test_count = sizeof(test_values) / sizeof(test_values[0]);
    
    for (size_t i = 0; i < test_count; ++i) {
        tree_node_t* found = tree_find_by_hash(tree, test_values[i]);
        if (i < test_count - 1) {
            HARD_ASSERT(found != nullptr, "node should be found");
            if (found == nullptr) {
                LOGGER_ERROR("test_find_by_hash: node '%s' not found", test_values[i]);
                return ERROR_INVALID_STRUCTURE;
            }
            HARD_ASSERT(strcmp(found->value, test_values[i]) == 0, "node value mismatch");
            LOGGER_DEBUG("test_find_by_hash: found node '%s' with hash=%lu", 
                        found->value, found->hash);
        } else {
            if (found != nullptr) {
                LOGGER_ERROR("test_find_by_hash: non-existent node '%s' was found", test_values[i]);
                return ERROR_INVALID_STRUCTURE;
            }
            LOGGER_DEBUG("test_find_by_hash: correctly did not find non-existent node '%s'", test_values[i]);
        }
    }
    
    return ERROR_NO;
}

static error_code test_empty_tree(FILE* dump_file) {
    LOGGER_DEBUG("test_empty_tree: started");
    
    tree_t tree = {};
    ON_DEBUG({
        tree.dump_file = dump_file;
    })
    error_code error = tree_init(&tree ON_DEBUG(, VER_INIT));
    HARD_ASSERT(error == ERROR_NO, "tree_init failed");
    if (error != ERROR_NO) {
        LOGGER_ERROR("test_empty_tree: tree_init failed, error=%lu", error);
        return error;
    }
    
    HARD_ASSERT(tree_is_empty(&tree), "new tree should be empty");
    
    error = tree_write_to_file(&tree, "test_empty_tree.txt");
    if (error != ERROR_NO) {
        LOGGER_ERROR("test_empty_tree: failed to write empty tree, error=%lu", error);
        tree_destroy(&tree);
        return error;
    }
    
    tree_t read_tree = {};
    error = tree_init(&read_tree ON_DEBUG(, VER_INIT));
    if (error != ERROR_NO) {
        LOGGER_ERROR("test_empty_tree: tree_init failed for read_tree, error=%lu", error);
        tree_destroy(&tree);
        return error;
    }
    ON_DEBUG({
        read_tree.dump_file = dump_file;
    })
    error = tree_read_from_file(&read_tree, "test_empty_tree.txt");
    if (error != ERROR_NO) {
        LOGGER_ERROR("test_empty_tree: failed to read empty tree, error=%lu", error);
        tree_destroy(&tree);
        return error;
    }
    
    HARD_ASSERT(tree_is_empty(&read_tree), "read tree should be empty");
    HARD_ASSERT(read_tree.size == 0, "read tree size should be 0");
    
    tree_destroy(&tree);
    tree_destroy(&read_tree);
    
    LOGGER_DEBUG("test_empty_tree: passed");
    return ERROR_NO;
}

static error_code test_single_node(FILE* dump_file) {
    LOGGER_DEBUG("test_single_node: started");
    
    tree_t tree = {};
    ON_DEBUG({
        tree.dump_file = dump_file;
    })
    error_code error = tree_init(&tree ON_DEBUG(, VER_INIT));
    HARD_ASSERT(error == ERROR_NO, "tree_init failed");
    if (error != ERROR_NO) {
        LOGGER_ERROR("test_single_node: tree_init failed, error=%lu", error);
        return error;
    }
    
    tree_node_t* root = tree_init_root(&tree, "root");
    HARD_ASSERT(root != nullptr, "tree_init_root failed");
    if (root == nullptr) {
        LOGGER_ERROR("test_single_node: failed to create root");
        tree_destroy(&tree);
        return ERROR_INSERT_FAIL;
    }
    
    HARD_ASSERT(tree.size == 1, "tree size should be 1");
    
    error = tree_write_to_file(&tree, "test_single_node.txt");
    if (error != ERROR_NO) {
        LOGGER_ERROR("test_single_node: failed to write tree, error=%lu", error);
        tree_destroy(&tree);
        return error;
    }
    
    tree_t read_tree = {};
    error = tree_init(&read_tree ON_DEBUG(, VER_INIT));
    if (error != ERROR_NO) {
        LOGGER_ERROR("test_single_node: tree_init failed for read_tree, error=%lu", error);
        tree_destroy(&tree);
        return error;
    }
    ON_DEBUG({
        read_tree.dump_file = dump_file;
    })
    error = tree_read_from_file(&read_tree, "test_single_node.txt");
    if (error != ERROR_NO) {
        LOGGER_ERROR("test_single_node: failed to read tree, error=%lu", error);
        tree_destroy(&tree);
        return error;
    }
    
    HARD_ASSERT(read_tree.size == 1, "read tree size should be 1");
    HARD_ASSERT(read_tree.root != nullptr, "read tree root should not be nullptr");
    HARD_ASSERT(strcmp(read_tree.root->value, "root") == 0, "root value mismatch");
    
    tree_destroy(&tree);
    tree_destroy(&read_tree);
    
    LOGGER_DEBUG("test_single_node: passed");
    return ERROR_NO;
}

static error_code test_find_by_hash_value(const tree_t* tree) {
    HARD_ASSERT(tree != nullptr, "tree is nullptr");
    
    LOGGER_DEBUG("test_find_by_hash_value: started");
    
    const char* test_values[] = {"Cat", "Dog", "Fox", "Wolf", "nonexistent"};
    size_t test_count = sizeof(test_values) / sizeof(test_values[0]);
    
    for (size_t i = 0; i < test_count; ++i) {
        tree_node_t* found = tree_find_by_hash_value(tree, test_values[i]);
        if (i < test_count - 1) {
            HARD_ASSERT(found != nullptr, "node should be found");
            if (found == nullptr) {
                LOGGER_ERROR("test_find_by_hash_value: node '%s' not found", test_values[i]);
                return ERROR_INVALID_STRUCTURE;
            }
            HARD_ASSERT(strcmp(found->value, test_values[i]) == 0, "node value mismatch");
            LOGGER_DEBUG("test_find_by_hash_value: found node '%s' with hash=%lu", 
                        found->value, found->hash);
        } else {
            if (found != nullptr) {
                LOGGER_ERROR("test_find_by_hash_value: non-existent node '%s' was found", test_values[i]);
                return ERROR_INVALID_STRUCTURE;
            }
            LOGGER_DEBUG("test_find_by_hash_value: correctly did not find non-existent node '%s'", test_values[i]);
        }
    }
    
    return ERROR_NO;
}

static error_code test_build_path_to_root(const tree_t* tree) {
    HARD_ASSERT(tree != nullptr, "tree is nullptr");
    
    LOGGER_DEBUG("test_build_path_to_root: started");
    
    tree_node_t* node1 = tree_find_by_hash_value(tree, "Cat");
    HARD_ASSERT(node1 != nullptr, "node 'Cat' not found");
    if (node1 == nullptr) {
        LOGGER_ERROR("test_build_path_to_root: node 'Cat' not found");
        return ERROR_INVALID_STRUCTURE;
    }
    
    stack_t path_stack1 = {};
    error_code error = tree_build_path_to_root(node1, tree, &path_stack1);
    if (error != ERROR_NO) {
        LOGGER_ERROR("test_build_path_to_root: failed to build path, error=%lu", error);
        stack_destroy(&path_stack1);
        return error;
    }
    
    tree_node_t** path1_nodes = nullptr;
    size_t path1_count = 0;
    size_t path1_capacity = 64;
    error_code pop_error = 0;
    path1_nodes = (tree_node_t**)calloc(path1_capacity, sizeof(tree_node_t*));
    if (path1_nodes == nullptr) {
        LOGGER_ERROR("test_build_path_to_root: calloc failed");
        stack_destroy(&path_stack1);
        return ERROR_MEM_ALLOC;
    }
    
    tree_node_t* temp_node = nullptr;
    temp_node = stack_pop(&path_stack1, &pop_error);
    while (pop_error == 0 && temp_node != nullptr) {
        if (path1_count >= path1_capacity) {
            path1_capacity *= 2;
            tree_node_t** new_nodes = (tree_node_t**)realloc(path1_nodes, path1_capacity * sizeof(tree_node_t*));
            if (new_nodes == nullptr) {
                LOGGER_ERROR("test_build_path_to_root: realloc failed");
                free(path1_nodes);
                stack_destroy(&path_stack1);
                return ERROR_MEM_ALLOC;
            }
            path1_nodes = new_nodes;
        }
        path1_nodes[path1_count++] = temp_node;
        temp_node = stack_pop(&path_stack1, &pop_error);
    }
    
    if (path1_count == 0) {
        LOGGER_ERROR("test_build_path_to_root: path should not be empty");
        free(path1_nodes);
        stack_destroy(&path_stack1);
        return ERROR_INVALID_STRUCTURE;
    }
    
    LOGGER_DEBUG("test_build_path_to_root: path1 has %zu nodes", path1_count);
    for (size_t i = 0; i < path1_count; i++) {
        if (path1_nodes[i]->value != nullptr) {
            LOGGER_DEBUG("test_build_path_to_root: path1[%zu] = '%s'", i, path1_nodes[i]->value);
        }
    }
    
    for (size_t i = path1_count; i > 0; i--) {
        error_code push_error = stack_push(&path_stack1, path1_nodes[i - 1]);
        if (push_error != 0) {
            LOGGER_ERROR("test_build_path_to_root: stack_push failed");
            free(path1_nodes);
            stack_destroy(&path_stack1);
            return ERROR_MEM_ALLOC;
        }
    }
    free(path1_nodes);
    
    tree_node_t* node2 = tree_find_by_hash_value(tree, "Wolf");
    HARD_ASSERT(node2 != nullptr, "node 'Wolf' not found");
    if (node2 == nullptr) {
        LOGGER_ERROR("test_build_path_to_root: node 'Wolf' not found");
        stack_destroy(&path_stack1);
        return ERROR_INVALID_STRUCTURE;
    }
    
    stack_t path_stack2 = {};
    error = tree_build_path_to_root(node2, tree, &path_stack2);
    if (error != ERROR_NO) {
        LOGGER_ERROR("test_build_path_to_root: failed to build path2, error=%lu", error);
        stack_destroy(&path_stack1);
        stack_destroy(&path_stack2);
        return error;
    }
    
    tree_node_t** path2_nodes = nullptr;
    size_t path2_count = 0;
    size_t path2_capacity = 64;
    pop_error = 0;
    path2_nodes = (tree_node_t**)calloc(path2_capacity, sizeof(tree_node_t*));
    if (path2_nodes == nullptr) {
        LOGGER_ERROR("test_build_path_to_root: calloc failed for path2");
        stack_destroy(&path_stack1);
        stack_destroy(&path_stack2);
        return ERROR_MEM_ALLOC;
    }
    
    temp_node = nullptr;
    temp_node = stack_pop(&path_stack2, &pop_error);
    while (pop_error == 0 && temp_node != nullptr) {
        if (path2_count >= path2_capacity) {
            path2_capacity *= 2;
            tree_node_t** new_nodes = (tree_node_t**)realloc(path2_nodes, path2_capacity * sizeof(tree_node_t*));
            if (new_nodes == nullptr) {
                LOGGER_ERROR("test_build_path_to_root: realloc failed");
                free(path2_nodes);
                stack_destroy(&path_stack1);
                stack_destroy(&path_stack2);
                return ERROR_MEM_ALLOC;
            }
            path2_nodes = new_nodes;
        }
        path2_nodes[path2_count++] = temp_node;
        temp_node = stack_pop(&path_stack2, &pop_error);
    }
    
    if (path2_count == 0) {
        LOGGER_ERROR("test_build_path_to_root: path2 should not be empty");
        free(path2_nodes);
        stack_destroy(&path_stack1);
        stack_destroy(&path_stack2);
        return ERROR_INVALID_STRUCTURE;
    }
    
    LOGGER_DEBUG("test_build_path_to_root: path2 has %zu nodes", path2_count);
    
    for (size_t i = path2_count; i > 0; i--) {
        error_code push_error = stack_push(&path_stack2, path2_nodes[i - 1]);
        if (push_error != 0) {
            LOGGER_ERROR("test_build_path_to_root: stack_push failed");
            free(path2_nodes);
            stack_destroy(&path_stack1);
            stack_destroy(&path_stack2);
            return ERROR_MEM_ALLOC;
        }
    }
    free(path2_nodes);
    
    stack_destroy(&path_stack1);
    stack_destroy(&path_stack2);
    
    return ERROR_NO;
}

static error_code test_print_path_as_phrase(const tree_t* tree) {
    HARD_ASSERT(tree != nullptr, "tree is nullptr");
    
    LOGGER_DEBUG("test_print_path_as_phrase: started");
    
    tree_node_t* cat_node = tree_find_by_hash_value(tree, "Cat");
    HARD_ASSERT(cat_node != nullptr, "node 'Cat' not found");
    if (cat_node == nullptr) {
        LOGGER_ERROR("test_print_path_as_phrase: node 'Cat' not found");
        return ERROR_INVALID_STRUCTURE;
    }
    
    printf("\n=== Test: Print path as phrase for Cat ===\n");
    error_code error = tree_print_path_as_phrase(cat_node, tree);
    if (error != ERROR_NO) {
        LOGGER_ERROR("test_print_path_as_phrase: failed to print path, error=%lu", error);
        return error;
    }
    
    LOGGER_DEBUG("test_print_path_as_phrase: passed");
    return ERROR_NO;
}

static error_code test_compare_paths(const tree_t* tree) {
    HARD_ASSERT(tree != nullptr, "tree is nullptr");
    
    LOGGER_DEBUG("test_compare_paths: started");
    
    tree_node_t* node1 = tree_find_by_hash_value(tree, "Cat");
    HARD_ASSERT(node1 != nullptr, "node 'Cat' not found");
    if (node1 == nullptr) {
        LOGGER_ERROR("test_compare_paths: node 'Cat' not found");
        return ERROR_INVALID_STRUCTURE;
    }
    
    tree_node_t* node2 = tree_find_by_hash_value(tree, "Wolf");
    HARD_ASSERT(node2 != nullptr, "node 'Wolf' not found");
    if (node2 == nullptr) {
        LOGGER_ERROR("test_compare_paths: node 'Wolf' not found");
        return ERROR_INVALID_STRUCTURE;
    }
    
    printf("\n");
    error_code error = tree_compare_paths_and_print(node1, node2, tree);
    if (error != ERROR_NO) {
        LOGGER_ERROR("test_compare_paths: failed to compare paths, error=%lu", error);
        return error;
    }
    
    return ERROR_NO;
}

static error_code run_all_tests(tree_t* tree) {
    HARD_ASSERT(tree != nullptr, "tree is nullptr");
    
    error_code error = ERROR_NO;
    
    printf("\n=== Test 1: Building tree ===\n");
    error |= test_build_tree(tree);
    if (error != ERROR_NO) {
        LOGGER_ERROR("run_all_tests: test_build_tree failed");
    } else {
        printf("Tree building test: PASSED\n");
    }
    
    ON_DEBUG({
        tree_dump(tree, VER_INIT, true, "After build");
    })
    
    printf("\n=== Test 2: Writing and reading tree ===\n");
    error_code io_error = test_write_read_tree(tree);
    if (io_error != ERROR_NO) {
        LOGGER_ERROR("run_all_tests: test_write_read_tree failed, error=%lu", io_error);
        error |= io_error;
    } else {
        printf("Tree write/read test: PASSED\n");
    }
    
    printf("\n=== Test 3: Hash search ===\n");
    error_code hash_error = test_find_by_hash(tree);
    if (hash_error != ERROR_NO) {
        LOGGER_ERROR("run_all_tests: test_find_by_hash failed, error=%lu", hash_error);
        error |= hash_error;
    } else {
        printf("Hash search test: PASSED\n");
    }
    
    printf("\n=== Test 4: Empty tree ===\n");
    error_code empty_error = test_empty_tree(tree->dump_file);
    if (empty_error != ERROR_NO) {
        LOGGER_ERROR("run_all_tests: test_empty_tree failed, error=%lu", empty_error);
        error |= empty_error;
    } else {
        printf("Empty tree test: PASSED\n");
    }
    
    printf("\n=== Test 5: Single node tree ===\n");
    error_code single_error = test_single_node(tree->dump_file);
    if (single_error != ERROR_NO) {
        LOGGER_ERROR("run_all_tests: test_single_node failed, error=%lu", single_error);
        error |= single_error;
    } else {
        printf("Single node tree test: PASSED\n");
    }
    
    printf("\n=== Test 6: Hash search (tree_find_by_hash_value) ===\n");
    error_code hash_value_error = test_find_by_hash_value(tree);
    if (hash_value_error != ERROR_NO) {
        LOGGER_ERROR("run_all_tests: test_find_by_hash_value failed, error=%lu", hash_value_error);
        error |= hash_value_error;
    } else {
        printf("Hash search test (tree_find_by_hash_value): PASSED\n");
    }
    
    printf("\n=== Test 7: Building path to root (tree_build_path_to_root) ===\n");
    error_code build_path_error = test_build_path_to_root(tree);
    if (build_path_error != ERROR_NO) {
        LOGGER_ERROR("run_all_tests: test_build_path_to_root failed, error=%lu", build_path_error);
        error |= build_path_error;
    } else {
        printf("Path to root building test: PASSED\n");
    }
    
    printf("\n=== Test 8: Print path as phrase ===\n");
    error_code print_path_error = test_print_path_as_phrase(tree);
    if (print_path_error != ERROR_NO) {
        LOGGER_ERROR("run_all_tests: test_print_path_as_phrase failed, error=%lu", print_path_error);
        error |= print_path_error;
    } else {
        printf("Print path as phrase test: PASSED\n");
    }
    
    printf("\n=== Test 9: Path comparison (tree_compare_paths_and_print) ===\n");
    error_code compare_paths_error = test_compare_paths(tree);
    if (compare_paths_error != ERROR_NO) {
        LOGGER_ERROR("run_all_tests: test_compare_paths failed, error=%lu", compare_paths_error);
        error |= compare_paths_error;
    } else {
        printf("Path comparison test: PASSED\n");
    }
    
    return error;
}

int main() {
    logger_initialize_stream(nullptr);
    LOGGER_DEBUG("main: started");
    
    error_code error = ERROR_NO;
    tree_t tree = {};
    
    error = tree_init(&tree ON_DEBUG(, VER_INIT));
    HARD_ASSERT(error == ERROR_NO, "tree_init failed");
    if (error != ERROR_NO) {
        LOGGER_ERROR("main: tree_init failed, error=%lu", error);
        return EXIT_FAILURE;
    }
    
    ON_DEBUG({
        tree.dump_file = fopen("tree_dump.html", "w");
        if (!tree.dump_file) {
            LOGGER_ERROR("main: failed to open dump file");
            tree_destroy(&tree);
            return EXIT_FAILURE;
        }
    })
    
    error = run_all_tests(&tree);

    printf("\n=== Akinator ===\n");
    akinator_run(&tree);
    ON_DEBUG({
        tree_dump(&tree, VER_INIT, true, "After akinator run");
    })

    ON_DEBUG({
        if (tree.dump_file) {
            fclose(tree.dump_file);
            tree.dump_file = nullptr;
        }
    })
    
    tree_destroy(&tree);
    
    if (error == ERROR_NO) {
        printf("\n=== All tests passed successfully! ===\n");
        LOGGER_DEBUG("main: all tests passed");
        return EXIT_SUCCESS;
    } else {
        printf("\n=== Some tests failed ===\n");
        LOGGER_ERROR("main: some tests failed, error=%lu", error);
        return EXIT_FAILURE;
    }
}
