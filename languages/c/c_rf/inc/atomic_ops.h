#ifndef ATOMIC_OPS_H_
#define ATOMIC_OPS_H_

#include <stdint.h>
#include <stdbool.h>

/*
 * Hosted compilers (Linux, macOS, MinGW) use the C11 atomics. Every other target, a microcontroller above all,
 * supplies the two functions below, usually with interrupts disabled around a plain read-modify-write.
 * Define CHSM_CFG_EXTERN_ATOMICS to supply them on a hosted compiler too.
 */
#if (__STDC_VERSION__ >= 201112L) && !defined(__STDC_NO_ATOMICS__) && !defined(CHSM_CFG_EXTERN_ATOMICS) \
    && (defined(__linux__) || defined(__APPLE__) || defined(__MINGW32__) || defined(__MINGW64__))
    #define BUILTIN_ATOMICS
    #include <stdatomic.h>
    #define atomic_compare_exchange_u16(obj, expected, desired) atomic_compare_exchange_strong(obj, expected, desired)
    #define atomic_fetch_add_u16(obj, value) atomic_fetch_add(obj, value)

    typedef _Atomic uint16_t atomic_uint16_t;
#endif

#ifndef BUILTIN_ATOMICS
    typedef volatile uint16_t atomic_uint16_t;
    /* atomic_compare_exchange_u16:
     * Atomically compares the contents of memory pointed to by obj with the
     * contents of memory pointed to by expected, and if those are bitwise equal,
     * replaces the former with desired (performs read-modify-write operation).
     * Otherwise, loads the actual contents of memory pointed to by obj into
     * *expected (performs load operation).
     */
    bool atomic_compare_exchange_u16(atomic_uint16_t *obj, uint16_t *expected, uint16_t desired);

    /* atomic_fetch_add_u16:
     * Atomically replaces the value pointed by obj with the result of addition of
     * value to the old value of obj, and returns the value obj held previously.
     * The operation is read-modify-write operation.
     */
    uint16_t atomic_fetch_add_u16(atomic_uint16_t *obj, uint16_t value);
#endif

#endif // ATOMIC_OPS_H_
