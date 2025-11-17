#include "akinator.h"
#include "logger.h"
#include "asserts.h"
#include "constants.h"

#include <stdio.h>
#include <string.h>
#include <stdlib.h>

static error_code read_line(char* buf, int cap, FILE* file);
static error_code promote_leaf_with_question(tree_t* tree, tree_node_t* leaf,
                                             const char* new_name,
                                             const char* question);


static error_code read_line(char* buf, int cap, FILE* file) {
    HARD_ASSERT(buf != nullptr, "buff is nullptr");

    if(cap == 0) {
        LOGGER_WARNING("read_line: Cap is 0");
        return ERROR_NO;
    }

    if (!fgets(buf, cap, file)) { 
        buf[0] = '\0'; 
        return ERROR_READ_FILE; 
    }

    size_t n = strlen(buf);
    if(n == 0) return ERROR_NO;
    if(buf[n - 1] != '\n') {
        LOGGER_WARNING("read_line: line too long for buffer");
        return ERROR_NO;
    }
    buf[n - 1] = '\0';
    return ERROR_NO;
}

static int ask_yes_no(const char* question, error_code* error) {
    HARD_ASSERT(question != nullptr, "question is nullptr");

    LOGGER_DEBUG("ask_yes_no: Asking question: %s", question);

    printf("%s (y/n): ", question);
    char ans[BUFFER_SIZE_8] = {};

    read_line(ans, sizeof ans, stdin);
    if(ans[0] == 'y' || ans[0] == 'Y') return 1;
    if(ans[0] == 'n' || ans[0] == 'N') return 0;
    printf("Unknown answer. Please respond with 'y' or 'n'.\n");

    read_line(ans, sizeof ans, stdin);
    if(ans[0] == 'y' || ans[0] == 'Y') return 1;
    if(ans[0] == 'n' || ans[0] == 'N') return 0;
    LOGGER_ERROR("ask_yes_no: Unknown answer after second attempt");
    printf("Unknown answer.\n");

    if (error) *error = ERROR_INCORRECT_ARGS;
    return -1;
}

static error_code promote_leaf_with_question(tree_t* tree, tree_node_t* leaf,
                                             const char* new_name,
                                             const char* question) {
    HARD_ASSERT(tree  != nullptr,     "tree is nullptr");
    HARD_ASSERT(leaf  != nullptr,     "leaf is nullptr");
    HARD_ASSERT(new_name  != nullptr, "new_name is nullptr");
    HARD_ASSERT(question  != nullptr, "question is nullptr");

    char* old_name = strdup(leaf->value ? leaf->value : "");
    if (!old_name) return ERROR_MEM_ALLOC;

    error_code error = ERROR_NO;
    error |= tree_replace_value(leaf, question);
    if (error != ERROR_NO) { free(old_name); return error; }

    tree_node_t* left  = tree_insert_left (tree, leaf, new_name);
    tree_node_t* right = tree_insert_right(tree, leaf, old_name);
    if (!left || !right) {
        free(old_name);
        return ERROR_INSERT_FAIL;
    }
    free(old_name);
    return ERROR_NO;
}

error_code akinator_run(tree_t* tree) {
    HARD_ASSERT(tree != nullptr, "tree is nullptr");

    error_code error = ERROR_NO;

    if (tree_is_empty(tree)) {
        if (!ask_yes_no("Tree is empty. Do you want to create a root?", &error)) return ERROR_NO;
        char buf[BUFFER_SIZE_128] = {};
        printf("Enter initial object (e.g., \"Cat\"): ");
        read_line(buf, sizeof buf, stdin);

        if (buf[0] == '\0')             return ERROR_INCORRECT_ARGS;
        if (!tree_init_root(tree, buf)) return ERROR_INSERT_FAIL;
    }
    tree_node_t* node = tree->root;
    while (node) {
        if (!node->left && !node->right) {
            char question[BUFFER_SIZE_256] = {};
            snprintf(question, sizeof(question), "Is it \"%s\"?", node->value ? node->value : "(null)");
            if (ask_yes_no(question, &error)) {
                if(error != ERROR_NO) return error;
                printf("Guessed it!\n");
            } else {
                char new_name[BUFFER_SIZE_128] = {};
                char new_question[BUFFER_SIZE_256] = {};
                printf("What did you think of? "); 
                read_line(new_name, sizeof new_name, stdin);

                printf("How does \"%s\" differ? Enter a question (it ...): ", new_name);
                read_line(new_question, sizeof new_question, stdin);

                error_code error = promote_leaf_with_question(tree, node, new_name, new_question);
                if (error != ERROR_NO) return error;
                printf("Added!\n"); 
            }
            break;
        } else {
            char question[BUFFER_SIZE_256] = {};
            snprintf(question, sizeof question, "Is it %s?", node->value ? node->value : "(?)");
            if (ask_yes_no(question, &error)) {
                if(error != ERROR_NO) return error;
                node = node->left;
            } else {
                node = node->right;
            }
        }
    }
    return ERROR_NO;
}


