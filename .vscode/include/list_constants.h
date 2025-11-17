/*
 * list_constants.h
 *
 * This header centralizes a number of magic values used by the list
 * implementation. Defining these values in one place improves the
 * readability of the code and makes it easier to adjust them later on.
 */

#ifndef LIST_CONSTANTS_H_INCLUDED
#define LIST_CONSTANTS_H_INCLUDED

/*
 * Minimum number of elements that can be stored in the list.  A small
 * capacity helps to prevent allocations of undersized arrays when the list
 * is first initialised.
 */
static constexpr size_t MIN_LIST_SIZE    = 3;

/*
 * A sentinel value used to mark nodes as unused.  Both the `prev` field
 * and the `val` field are compared against this constant to determine
 * whether a node is part of the free list or the active list.
 */
static constexpr int   POISON           = -1;

/*
 * Factors controlling dynamic growth and shrinkage of the backing array.
 * When the list grows past its current capacity, the array is multiplied
 * by GROWTH_FACTOR.  When the list has shrunk sufficiently, the array may
 * be reduced by dividing by REDUCTION_FACTOR (not currently implemented).
 */
static constexpr float REDUCTION_FACTOR = 4.0f;
static constexpr float GROWTH_FACTOR    = 2.0f;

/*
 * Canary value placed at the beginning and end of the array in debug
 * builds.  If these values are modified, the list verification code will
 * detect possible buffer overruns or memory corruption.
 */
static constexpr float CANARY_NUM       = 10101.0f;

#endif /* LIST_CONSTANTS_H_INCLUDED */