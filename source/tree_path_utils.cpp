#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#include "asserts.h"
#include "logger.h"
#include "tree_path_utils.h"
#include "tree_operations.h"
#include "tree_info.h"
#include "../StackDead-main/stack.h"
#include "../StackDead-main/error_handlers.h"


static tree_node_t* find_by_hash_recursive_impl(tree_node_t* node, unsigned long target_hash, const char* value) {
    if (node == nullptr) return nullptr;
    
    if (node->hash == target_hash && node->value != nullptr && strcmp(node->value, value) == 0) {
        return node;
    }

    tree_node_t* left = find_by_hash_recursive_impl(node->left, target_hash, value);
    if (left != nullptr) return left;
    
    return find_by_hash_recursive_impl(node->right, target_hash, value);
}

tree_node_t* tree_find_by_hash_value(const tree_t* tree, const char* value) {
    HARD_ASSERT(tree != nullptr, "tree pointer is nullptr");
    HARD_ASSERT(value != nullptr, "value is nullptr");
    HARD_ASSERT(value[0] != '\0', "value is empty");
    
    LOGGER_DEBUG("tree_find_by_hash_value: started, value=%s", value);
    
    unsigned long target_hash = tree_hash_string(value);
    return find_by_hash_recursive_impl(tree->root, target_hash, value);
}

error_code tree_build_path_to_root(tree_node_t* node, const tree_t* tree, stack_t* path_stack) {
    HARD_ASSERT(tree != nullptr, "tree pointer is nullptr");
    HARD_ASSERT(path_stack != nullptr, "path_stack is nullptr");
    
    LOGGER_DEBUG("tree_build_path_to_root: started");
    
    if (node == nullptr) {
        LOGGER_WARNING("tree_build_path_to_root: node is nullptr");
        return ERROR_NULL_ARG;
    }
    

    error_code stack_error = 0;
    ON_DEBUG({
        ver_data ver_info = VAR_INIT;
        stack_error = stack_init(path_stack, 128 ON_DEBUG(, ver_info));
    })
    if (stack_error != 0) {
        LOGGER_ERROR("tree_build_path_to_root: stack_init failed");
        return ERROR_MEM_ALLOC;
    }
    
    
    tree_node_t* current = node;
    while (current != nullptr && current != tree->head) {
        error_code push_error = stack_push(path_stack, current);
        if (push_error != 0) {
            LOGGER_ERROR("tree_build_path_to_root: stack_push failed");
            return ERROR_MEM_ALLOC;
        }
        
        current = current->parent;
    }
    
    LOGGER_DEBUG("tree_build_path_to_root: path built");
    return ERROR_NO;
}

inline static const char* get_node_value(tree_node_t* node) {
    if (node == nullptr) {
        return nullptr;
    }
    return node->value;
}

static void print_property_list(stack_t* stack, const char* prefix) {
    HARD_ASSERT(stack != nullptr, "stack is nullptr");
    
    error_code pop_error = 0;
    bool is_first = true;
    
    while (stack->size > 0) {
        tree_node_t* node = stack_pop(stack, &pop_error);
        if (pop_error != 0) {
            break;
        }
        const char* value = get_node_value(node);
        if (value != nullptr) {
            if (is_first) {
                printf("%s %s", prefix, value);
                is_first = false;
            } else {
                printf(" and %s", value);
            }
        }
    }
}

error_code tree_print_path_as_phrase(tree_node_t* node, const tree_t* tree) {
    HARD_ASSERT(node != nullptr, "node is nullptr");
    HARD_ASSERT(tree != nullptr, "tree is nullptr");
    
    LOGGER_DEBUG("tree_print_path_as_phrase: started");
    
    stack_t path_stack = {};
    error_code error = tree_build_path_to_root(node, tree, &path_stack);
    if (error != ERROR_NO) {
        LOGGER_ERROR("tree_print_path_as_phrase: failed to build path, error=%lu", error);
        return error;
    }
    
    if (path_stack.size == 0) {
        LOGGER_ERROR("tree_print_path_as_phrase: path stack is empty");
        return ERROR_INVALID_STRUCTURE;
    }
    
    const char* object_name = get_node_value(node);
    if (object_name == nullptr) {
        object_name = "(unknown)";
    }
    printf("\"%s\" is", object_name);

    error_code pop_error = 0;
    if(path_stack.size > 1) {
        tree_node_t* current_node = stack_pop(&path_stack, &pop_error);
        const char* value = get_node_value(current_node);
        printf(" %s", value);
    }
    while (path_stack.size > 1) {
        tree_node_t* current_node = stack_pop(&path_stack, &pop_error);
        if (pop_error != 0 ) {
            break;
        }
        
        const char* value = get_node_value(current_node);
        if (value != nullptr) {
            printf(" and %s", value);
        }
    }
    printf("\n");

    stack_destroy(&path_stack);
    
    return ERROR_NO;
}

static error_code verify_stacks(stack_t* stack1, stack_t* stack2) {
    HARD_ASSERT(stack1 != nullptr, "stack1 is nullptr");
    HARD_ASSERT(stack2 != nullptr, "stack2 is nullptr");
    
    error_code verify_error1 = 0;
    error_code verify_error2 = 0;
    ON_DEBUG({
        verify_error1 = stack_verify(stack1);
        verify_error2 = stack_verify(stack2);
    })
    
    if (verify_error1 != 0 || verify_error2 != 0) {
        LOGGER_ERROR("verify_stacks: stack verification failed");
        return ERROR_INVALID_STRUCTURE;
    }
    
    if (stack1->size == 0 || stack2->size == 0) {
        LOGGER_ERROR("verify_stacks: one or both stacks are empty");
        return ERROR_INVALID_STRUCTURE;
    }
    
    return ERROR_NO;
}


static void print_common_properties(stack_t* stack1, stack_t* stack2, const char* name2, const char* name1) {
    HARD_ASSERT(stack1 != nullptr, "stack1 is nullptr");
    HARD_ASSERT(stack2 != nullptr, "stack2 is nullptr");
    HARD_ASSERT(name1 != nullptr, "name1 is nullptr");
    HARD_ASSERT(name2 != nullptr, "name2 is nullptr");
    
    error_code pop_error = 0;
    bool has_common = false;
    bool is_first = true;
    
    while (stack1->size > 1 && stack2->size > 1) {
        tree_node_t* node1 = stack_pop(stack1, &pop_error);
        if (pop_error != 0) {
            break;
        }
        
        tree_node_t* node2 = stack_pop(stack2, &pop_error);
        if (pop_error != 0) {
            error_code push_error = stack_push(stack1, node1);
            if (push_error != 0) {
                LOGGER_ERROR("print_common_properties: failed to restore node1");
                return;
            }
            break;
        }
        
        const char* val1 = get_node_value(node1);
        const char* val2 = get_node_value(node2);
        
        if (val1 == nullptr || val2 == nullptr || node1->hash != node2->hash || strcmp(val1, val2) != 0) {
            error_code push_error1 = stack_push(stack1, node1);
            error_code push_error2 = stack_push(stack2, node2);
            if (push_error1 != 0 || push_error2 != 0) {
                LOGGER_ERROR("print_common_properties: failed to restore nodes");
                return;
            }
            break;
        }
        
        if (!has_common) {
            printf("\"%s\" and \"%s\" is both", name1, name2);
            has_common = true;
        }
        
        if (is_first) {
            printf(" %s", val1);
            is_first = false;
        } else {
            printf(" and %s", val1);
        }
    }
    
    if (has_common) {
        printf(".");
    }
}

static void print_unique_properties(stack_t* stack1, stack_t* stack2, const char* name1, const char* name2) {
    HARD_ASSERT(stack1 != nullptr, "stack1 is nullptr");
    HARD_ASSERT(stack2 != nullptr, "stack2 is nullptr");
    HARD_ASSERT(name1 != nullptr, "name1 is nullptr");
    HARD_ASSERT(name2 != nullptr, "name2 is nullptr");
    
    bool has_diff1 = (stack1->size > 1);
    bool has_diff2 = (stack2->size > 1);
    
    if (!has_diff1 && !has_diff2) {
        return;
    }
    
    if (has_diff1) {
        printf(" \"%s\" is no", name1);
        error_code pop_error = 0;
        bool is_first = true;
        
        while (stack1->size > 1) {
            tree_node_t* node = stack_pop(stack1, &pop_error);
            if (pop_error != 0) {
                break;
            }
            const char* value = get_node_value(node);
            if (value != nullptr) {
                if (is_first) {
                    printf(" %s", value);
                    is_first = false;
                } else {
                    printf(" and %s", value);
                }
            }
        }
        printf(".");
    }
    
    if (has_diff2) {
        if (has_diff1) {
            printf(" And");
        }
        printf(" \"%s\" is not", name2);
        error_code pop_error = 0;
        bool is_first = true;
        
        while (stack2->size > 1) {
            tree_node_t* node = stack_pop(stack2, &pop_error);
            if (pop_error != 0) {
                break;
            }
            const char* value = get_node_value(node);
            if (value != nullptr) {
                if (is_first) {
                    printf(" %s", value);
                    is_first = false;
                } else {
                    printf(" and %s", value);
                }
            }
        }
        printf(".");
    }
}

error_code tree_compare_paths_and_print(tree_node_t* node1, tree_node_t* node2, const tree_t* tree) {
    HARD_ASSERT(node1 != nullptr, "node1 is nullptr");
    HARD_ASSERT(node2 != nullptr, "node2 is nullptr");
    HARD_ASSERT(tree != nullptr, "tree is nullptr");
    
    LOGGER_DEBUG("tree_compare_paths_and_print: started");
    
    stack_t stack1 = {};
    error_code error = tree_build_path_to_root(node1, tree, &stack1);
    if (error != ERROR_NO) {
        LOGGER_ERROR("tree_compare_paths_and_print: failed to build path1, error=%lu", error);
        return error;
    }
    
    stack_t stack2 = {};
    error = tree_build_path_to_root(node2, tree, &stack2);
    if (error != ERROR_NO) {
        LOGGER_ERROR("tree_compare_paths_and_print: failed to build path2, error=%lu", error);
        return error;
    }
    
    error = verify_stacks(&stack1, &stack2);
    if (error != ERROR_NO) {
        return error;
    }
    
    const char* name1 = get_node_value(node1);
    const char* name2 = get_node_value(node2);
    if (name1 == nullptr) {
        name1 = "(unknown)";
    }
    if (name2 == nullptr) {
        name2 = "(unknown)";
    }
    
    size_t size1_before = stack1.size;
    size_t size2_before = stack2.size;
    
    print_common_properties(&stack1, &stack2, name1, name2);
    
    bool has_common = (stack1.size < size1_before || stack2.size < size2_before);
    if (has_common && (stack1.size > 1 || stack2.size > 1)) {
        printf(" But");
    }
    
    print_unique_properties(&stack1, &stack2, name2, name1);
    
    printf("\n");
    
    stack_destroy(&stack1);
    stack_destroy(&stack2);
    
    return ERROR_NO;
}

