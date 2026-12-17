/**
 * @file assert.h
 * @brief The C library's assert.h, with a failed assert() failing the test (src/host_test.c) instead of ending the
 *        executable: on the board asserts are on (CONFIG_COMPILER_OPTIMIZATION_ASSERTIONS_ENABLE) and a failed one
 *        stops it, so code that must assert is run in HOST_EXPECT_FAIL. NDEBUG turns it off, as in the C library.
 *        Not guarded: like the C library's, it may be included again after NDEBUG changes.
 */
#include_next <assert.h>

#undef assert
#ifdef NDEBUG
#define assert(expr) ((void)0)
#else
/** @brief Fails the running test on a failed assert(). Does not return. */
void host_c_assert_failed(const char* expr, const char* file, int line) __attribute__((__noreturn__));
#define assert(expr) ((expr) ? (void)0 : host_c_assert_failed(#expr, __FILE__, __LINE__))
#endif
