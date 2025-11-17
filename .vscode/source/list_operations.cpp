/*
 * list_operations.cpp
 *
 * This translation unit implements the core operations for the array based
 * doubly linked list used by the project.  Responsibilities include
 * initialising and destroying a list, inserting and removing nodes, and
 * ensuring that the underlying storage grows as needed.  Helper
 * functions are kept internal via an anonymous namespace.
 */

#include "list_data.h"
#include "logger.h"
#include "asserts.h"
#include "error_handler.h"
#include "list_constants.h"

#include <cstdlib>
#include <cstring>
#include <utility>

// Forward declaration of verification function implemented in
// list_verification.cpp.  This avoids introducing a circular
// dependency via list_data.h.
error_code list_verify(list_t* list, ver_info_t ver_info, bool is_visual_dump);

namespace {

/*
 * Initialise the free list for a range of indices.  All nodes in
 * [start_index, end_index) will be added to a singly linked free list.
 */
void init_free_list(list_t* list, size_t start_index, size_t end_index) {
    for (size_t i = start_index; i + 1 < end_index; ++i) {
        list->arr[i].next = static_cast<int>(i + 1);
        list->arr[i].prev = POISON;
        list->arr[i].val  = POISON;
    }
    // The last node in the range points to -1 to mark end of free list
    list->arr[end_index - 1].next = -1;
    list->arr[end_index - 1].prev = POISON;
    list->arr[end_index - 1].val  = POISON;
}

/*
 * Grow the underlying array backing a list to accommodate at least
 * `new_capacity` nodes.  Existing contents are preserved.  In debug
 * builds two additional sentinel nodes are maintained at index 0 and
 * `new_capacity` for canary checking.
 */
static error_code list_recalloc(list_t* list, size_t new_capacity) {
    HARD_ASSERT(list != nullptr, "list is nullptr");
    HARD_ASSERT(list->arr != nullptr, "arr is nullptr");

    if (new_capacity == 0) {
        LOGGER_WARNING("Attempting to realloc to zero capacity");
    }

    // Allocate space for capacity (+1 for head) and extra canary in debug
    size_t alloc_count = new_capacity ON_DEBUG(+ 1);
    size_t new_bytes   = alloc_count * sizeof(node_t);
    LOGGER_DEBUG("Reallocating %lu bytes for list", new_bytes);

    node_t* new_block = static_cast<node_t*>(realloc(list->arr, new_bytes));
    if (new_block == nullptr) {
        LOGGER_ERROR("Realloc failed");
        return ERROR_MEM_ALLOC;
    }
    list->arr = new_block;

    ON_DEBUG({
        // Reset canary values after resizing
        new_block[0].val            = CANARY_NUM;
        new_block[new_capacity].val = CANARY_NUM;
    })

    // Link the newly allocated nodes onto the free list.  If the list
    // previously had no free nodes then the head of the free list is
    // simply the old capacity.  Otherwise append the new nodes to the
    // existing free chain.
    size_t old_capacity = list->capacity;
    if (list->free_head == -1) {
        list->free_head = static_cast<int>(old_capacity);
        init_free_list(list, old_capacity, new_capacity);
    } else {
        // Find the last node in the free list
        int last_free = list->free_head;
        while (last_free != -1 && list->arr[last_free].next != -1) {
            last_free = list->arr[last_free].next;
        }
        if (last_free != -1) {
            list->arr[last_free].next = static_cast<int>(old_capacity);
        }
        init_free_list(list, old_capacity, new_capacity);
    }
    list->capacity = new_capacity;
    return ERROR_NO;
}

/*
 * Ensure that the list has enough capacity to store `size + 1` nodes.
 * When the list grows beyond the current capacity the underlying array
 * is reallocated with the growth factor specified in list_constants.h.
 */
static error_code normalize_capacity(list_t* list) {
    HARD_ASSERT(list != nullptr, "list is nullptr");
    LOGGER_DEBUG("Normalising capacity (size: %lu, capacity: %lu)",
                 list->size, list->capacity);
    if (list->size + 1 > list->capacity) {
        size_t new_capacity = static_cast<size_t>(list->capacity * GROWTH_FACTOR);
        LOGGER_DEBUG("Growing list to capacity %lu", new_capacity);
        return list_recalloc(list, new_capacity);
    }
    // In debug builds additional verification can be performed by
    // calling list_verify externally.  We deliberately avoid linking
    // against list_verify here to keep this unit self contained.
    return ERROR_NO;
}

} // end anonymous namespace

/*
 * Public API
 */

error_code list_init(list_t* list_return, size_t capacity ON_DEBUG(, ver_info_t ver_info)) {
    HARD_ASSERT(list_return != nullptr, "list_return is nullptr");
    LOGGER_DEBUG("Initialising list with requested capacity %lu", capacity);

    // Enforce a minimum capacity so that the list always has space for
    // internal bookkeeping nodes.  This avoids reallocating for trivial
    // lists of size zero.
    if (capacity < MIN_LIST_SIZE) {
        LOGGER_INFO("Requested capacity too small, adjusting to %lu", MIN_LIST_SIZE);
        capacity = MIN_LIST_SIZE;
    }

    // Allocate one extra element for the head sentinel (index 0).  In
    // debug builds another element at the end acts as the canary.
    size_t alloc_count = capacity + 1 ON_DEBUG(+ 1);
    LOGGER_DEBUG("Allocating %lu nodes", alloc_count);
    node_t* arr = static_cast<node_t*>(calloc(alloc_count, sizeof(node_t)));
    if (arr == nullptr) {
        LOGGER_ERROR("calloc failed during list initialisation");
        return ERROR_MEM_ALLOC;
    }

    // Populate free list entries.  Slots 1..capacity-1 are initially free.
    for (size_t i = 0; i + 1 < capacity; ++i) {
        arr[i].next = static_cast<int>(i + 1);
        arr[i].prev = POISON;
        arr[i].val  = POISON;
    }
    // Mark final free element
    arr[capacity - 1].next = -1;
    arr[capacity - 1].prev = POISON;
    arr[capacity - 1].val  = POISON;

    // Set up sentinel node at index 0
    arr[0].next = 0;
    arr[0].prev = 0;
    arr[0].val  = CANARY_NUM;
    ON_DEBUG({
        // Store canary at end of array in debug builds
        arr[capacity].val = CANARY_NUM;
    })

    // Assemble list structure
    list_t list = {};
    list.arr       = arr;
    list.capacity  = capacity;
    list.size      = 1;          // count sentinel node
    list.head      = 0;
    list.tail      = 0;
    list.free_head = 1;
    ON_DEBUG({
        list.ver_info = ver_info;
    })

    *list_return = list;
    ON_DEBUG({
        // Verify correctness of freshly initialised list
        error_code err = list_verify(&list, VER_INIT, false);
        if (err != ERROR_NO) {
            return err;
        }
    })
    return ERROR_NO;
}

error_code list_dest(list_t* list) {
    HARD_ASSERT(list != nullptr, "list is nullptr");
    HARD_ASSERT(list->arr != nullptr, "list->arr is nullptr");
    LOGGER_DEBUG("Destroying list");
    free(list->arr);
    list->arr = nullptr;
    list->capacity = 0;
    list->size = 0;
    list->head = list->tail = list->free_head = 0;
    return ERROR_NO;
}

/*
 * Insert a new node immediately after `insert_index`.  The new node
 * receives the supplied value and its index within the backing array is
 * returned.  On failure `-1` is returned.
 */
int list_insert(list_t* list, int insert_index, double val) {
    HARD_ASSERT(list != nullptr, "list is nullptr");
    LOGGER_DEBUG("Inserting value %lf after index %d", val, insert_index);

    // Bounds check the insertion index.  Index zero is reserved for the
    // sentinel and cannot be used for data insertion.
    if (insert_index < 0 || static_cast<size_t>(insert_index) >= list->capacity) {
        LOGGER_ERROR("insert_index %d out of bounds", insert_index);
        return -1;
    }

    // Acquire a free slot from the free list.  If no free slot is
    // available then the list must be grown.
    int free_index = list->free_head;
    if (free_index == -1) {
        LOGGER_ERROR("No free cells available, grow required");
        // Attempt to grow the list.  If this fails return immediately.
        error_code grow_err = normalize_capacity(list);
        if (grow_err != ERROR_NO) {
            return -1;
        }
        free_index = list->free_head;
        if (free_index == -1) {
            // Should not happen after successful growth
            return -1;
        }
    }
    // Remove the acquired slot from the free list
    list->free_head = list->arr[free_index].next;

    // Link the new node into the list
    int next_index  = list->arr[insert_index].next;
    list->arr[free_index].val  = val;
    list->arr[free_index].next = next_index;
    list->arr[free_index].prev = insert_index;

    // Update surrounding nodes to reference the new index
    list->arr[insert_index].next = free_index;
    list->arr[next_index].prev   = free_index;

    // Update head and tail pointers to maintain sentinel fields
    list->head = list->arr[0].next;
    list->tail = list->arr[0].prev;

    list->size++;
    ON_DEBUG({
        error_code err = list_verify(list, VER_INIT, false);
        if (err != ERROR_NO) {
            return -1;
        }
    })
    // Ensure sufficient capacity for future insertions
    error_code cap_err = normalize_capacity(list);
    if (cap_err != ERROR_NO) {
        LOGGER_ERROR("Failed to normalise capacity after insert");
        return -1;
    }

    return free_index;
}

/*
 * Convenience wrapper around list_insert that inserts at the logical
 * position `insert_index` in the list.  The logical position is
 * converted to a physical array index by traversing from the head.
 */
int list_insert_auto(list_t* list, int insert_index, double val) {
    HARD_ASSERT(list != nullptr, "list is nullptr");
    if (insert_index < 0 || insert_index > static_cast<int>(list->size)) {
        LOGGER_ERROR("list_insert_auto: insert_index %d out of range", insert_index);
        return -1;
    }
    int physical = list->head;
    for (int i = 0; i < insert_index; ++i) {
        physical = list->arr[physical].next;
    }
    return list_insert(list, physical, val);
}

/*
 * Insert a new value immediately before the element at `insert_index`.
 * Equivalent to inserting after the previous node in the list.
 */
int list_insert_before(list_t* list, int insert_index, double val) {
    HARD_ASSERT(list != nullptr, "list is nullptr");
    LOGGER_DEBUG("Inserting before physical index %d", insert_index);
    if (insert_index <= 0 || static_cast<size_t>(insert_index) >= list->capacity) {
        LOGGER_ERROR("list_insert_before: insert_index %d invalid", insert_index);
        return -1;
    }
    int prev_index = list->arr[insert_index].prev;
    return list_insert(list, prev_index, val);
}

/*
 * Remove the node at physical index `remove_index`.  The removed index
 * is placed at the head of the free list.  If the supplied index is
 * invalid or refers to a free node then an error code is returned.
 */
error_code list_remove(list_t* list, int remove_index) {
    HARD_ASSERT(list != nullptr, "list is nullptr");
    LOGGER_DEBUG("Removing node at physical index %d", remove_index);

    if (remove_index <= 0 || static_cast<size_t>(remove_index) >= list->capacity) {
        LOGGER_ERROR("list_remove: index %d out of range", remove_index);
        return ERROR_INCORRECT_INDEX;
    }
    // Verify that the node is not already free
    if (list_node_is_free(&list->arr[remove_index])) {
        LOGGER_ERROR("list_remove: node %d is already free", remove_index);
        return ERROR_INCORRECT_INDEX;
    }

    int prev_index = list->arr[remove_index].prev;
    int next_index = list->arr[remove_index].next;

    // Unlink from active chain
    list->arr[prev_index].next = next_index;
    list->arr[next_index].prev = prev_index;

    // Update sentinel head/tail
    list->head = list->arr[0].next;
    list->tail = list->arr[0].prev;

    // Add removed node to free list
    list->arr[remove_index].next = list->free_head;
    list->arr[remove_index].prev = POISON;
    list->arr[remove_index].val  = POISON;
    list->free_head = remove_index;

    list->size--;
    ON_DEBUG({
        error_code err = list_verify(list, VER_INIT, false);
        if (err != ERROR_NO) {
            return err;
        }
    })
    return ERROR_NO;
}

/*
 * Convenience wrapper around list_remove that removes the logical node at
 * position `remove_index` (zero based) in the list.  The position is
 * converted to a physical index by traversing from the head.
 */
error_code list_remove_auto(list_t* list, int remove_index) {
    HARD_ASSERT(list != nullptr, "list is nullptr");
    LOGGER_DEBUG("Removing logical index %d", remove_index);
    if (remove_index < 0 || remove_index >= static_cast<int>(list->size - 1)) {
        LOGGER_ERROR("list_remove_auto: remove_index %d out of range", remove_index);
        return ERROR_INCORRECT_INDEX;
    }
    int physical_index = list->head;
    for (int i = 0; i < remove_index; ++i) {
        physical_index = list->arr[physical_index].next;
    }
    return list_remove(list, physical_index);
}

/*
 * Swap the contents of the nodes at `first_idx` and `second_idx`.  The
 * linkage of surrounding nodes is updated to point to the swapped
 * elements.  Invalid indices result in an error.
 */
error_code list_swap(list_t* list, int first_idx, int second_idx) {
    HARD_ASSERT(list != nullptr, "list is nullptr");
    HARD_ASSERT(list->arr != nullptr, "arr is nullptr");
    LOGGER_DEBUG("Swapping indices %d and %d", first_idx, second_idx);
    if (first_idx <= 0 || second_idx <= 0 ||
        static_cast<size_t>(first_idx) >= list->capacity ||
        static_cast<size_t>(second_idx) >= list->capacity) {
        LOGGER_ERROR("list_swap: one or both indices out of range");
        return ERROR_INCORRECT_INDEX;
    }
    // Can't swap sentinel
    if (first_idx == 0 || second_idx == 0) {
        LOGGER_ERROR("list_swap: index 0 is sentinel and cannot be swapped");
        return ERROR_INCORRECT_INDEX;
    }

    node_t* first_elem  = &list->arr[first_idx];
    node_t* second_elem = &list->arr[second_idx];

    // Replicate original swap semantics: adjust neighbouring pointers
    // around the first element, then swap the node contents.  When one
    // of the elements is free the freed one adopts the other's
    // contents while the donor is poisoned.
    if (!list_node_is_free(first_elem) && !list_node_is_free(second_elem)) {
        // update neighbours for the first element to point to the second index
        list->arr[first_elem->next].prev = second_idx;
        list->arr[first_elem->prev].next = second_idx;
        node_t temp = *first_elem;
        *first_elem = *second_elem;
        *second_elem = temp;
    } else if (!list_node_is_free(second_elem)) {
        // first is free, second is occupied
        list->arr[second_elem->next].prev = first_idx;
        list->arr[second_elem->prev].next = first_idx;
        *first_elem = *second_elem;
        second_elem->val  = POISON;
        second_elem->prev = POISON;
        second_elem->next = POISON;
    } else {
        // second is free, first is occupied
        list->arr[first_elem->next].prev = second_idx;
        list->arr[first_elem->prev].next = second_idx;
        *second_elem = *first_elem;
        first_elem->val  = POISON;
        first_elem->prev = POISON;
        first_elem->next = POISON;
    }
    // Further verification of the list can be performed by callers if desired
    return ERROR_NO;
}