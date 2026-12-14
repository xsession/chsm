#ifndef OD_H
#define OD_H

#include <stddef.h>
#include <stdbool.h>
#include <stdint.h>
#include "mem_driver_if.h"
#include "limits.h"

/*
 * Object dictionary: a list of entries, one per sub-index, that point to variables of the application. A dictionary may
 * contain others (OD_EXTENSION), so a profile or a module can bring its own objects.
 */

typedef enum {
    OD_ATTR_READ =          0x01,   // Readable
    OD_ATTR_WRITE =         0x02,   // Writable
    OD_ATTR_STORE =         0x04,   // Saved by "store parameters" (0x1010) in non volatile memory
    OD_ATTR_PERSISTENT =    0x08,   // Saved like OD_ATTR_STORE, but "restore defaults" (0x1011) leaves it alone
    OD_ATTR_MAPPABLE =      0x10,   // Can be mapped in PDO
    OD_ATTR_OBJECT_DICT =   0x20,   // The object pointer in this struct points to another object dictionary
    OD_ATTR_32BIT_SIZE =    0x40,   // Not used, sizes have 32 bits
    OD_ATTR_STRING =        0x80,   // Text: uploads end at the terminator, downloads may be shorter than the variable
    OD_ATTR_DOMAIN =        0x100,  // No variable: the hook gives and takes the data piece by piece
    OD_ATTR_NUMBER =        0x200,  // Set by OD_NUMBER: 2, 4 or 8 bytes are one number (matters on big endian processors)
    OD_ATTR_RW =            OD_ATTR_READ | OD_ATTR_WRITE,
} od_entry_flags_ten;

typedef enum od_op_ten
{
    OD_OP_READ,             // before an upload: refresh the variable; a domain puts its length into size_u32
    OD_OP_CHECK,            // before a download of up to 8 bytes is stored: data_pu8 has the new value, little endian
    OD_OP_WRITTEN,          // the variable has its new value
    OD_OP_DOMAIN_READ,      // put size_u32 bytes from offset_u32 into data_pu8; the offset may go back by one block
    OD_OP_DOMAIN_WRITE,     // take size_u32 bytes from data_pu8 for offset_u32
    OD_OP_DOMAIN_END,       // the download is complete, size_u32 is its length
} od_op_ten;

typedef struct od_entry_tst od_entry_tst;
struct co_node_tst;

typedef struct od_access_tst
{
    struct co_node_tst* node_pst;
    const od_entry_tst* entry_pst;
    od_op_ten           op_en;
    uint32_t            offset_u32;
    uint32_t            size_u32;
    uint8_t*            data_pu8;
} od_access_tst;

/* Returns 0 or an SDO abort code (sdo.h); a WRITTEN that fails is reported, the value stays. */
typedef uint32_t (*od_hook_tpft)(od_access_tst *access_pst);

struct od_entry_tst
{
    uintptr_t       addr_u;         // Object address
    uint32_t        mlx_u32;        // Index + subindex
    uint32_t        size_u32;       // Object size in bytes
    uint16_t        flags_u16;      // Object attributes
    od_hook_tpft    hook_pft;       // Called on access, or NULL
    void*           context_pv;     // For the hook
};

typedef struct object_dictionary_tst
{
    mem_driver_if_tst*  mem_drv_pst;    // Not used; kept for programs that set it
    uint32_t            mlx_mask_u32;   // Not used; kept for programs that set it
    const od_entry_tst* objects_ast;    // Pointer to the object list
} object_dictionary_tst;

#define OD_MLX(INDEX, SUB) (((uint32_t)(INDEX) << 8) | (SUB))

#define OD_ENTRY_TERMINATOR {.mlx_u32 = 0, .addr_u = 0, .size_u32 = 0, .flags_u16 = 0}

#define OD_ENTRY_HOOK(MLX, OBJ, FLAGS, HOOK, CONTEXT) { \
    .mlx_u32    = MLX,                          \
    .addr_u     = (uintptr_t)(&OBJ),            \
    .size_u32   = sizeof(OBJ)*(CHAR_BIT/8),     \
    .flags_u16  = FLAGS,                        \
    .hook_pft   = HOOK,                         \
    .context_pv = CONTEXT                       \
    }

#define OD_ENTRY_DEF(MLX, OBJ, FLAGS)           OD_ENTRY_HOOK(MLX, OBJ, FLAGS, NULL, NULL)
#define OD_NUMBER(MLX, OBJ, FLAGS)              OD_ENTRY_HOOK(MLX, OBJ, (FLAGS) | OD_ATTR_NUMBER, NULL, NULL)
#define OD_NUMBER_HOOK(MLX, OBJ, FLAGS, HOOK, CONTEXT) OD_ENTRY_HOOK(MLX, OBJ, (FLAGS) | OD_ATTR_NUMBER, HOOK, CONTEXT)

#define OD_DOMAIN(MLX, FLAGS, HOOK, CONTEXT) {  \
    .mlx_u32    = MLX,                          \
    .size_u32   = UINT32_MAX,                   \
    .flags_u16  = (FLAGS) | OD_ATTR_DOMAIN,     \
    .hook_pft   = HOOK,                         \
    .context_pv = CONTEXT                       \
    }

#define OD_EXTENSION(OD) {                      \
    .mlx_u32    = 0,                            \
    .addr_u     = (uintptr_t)(&OD),             \
    .size_u32   = 1,                            \
    .flags_u16  = OD_ATTR_OBJECT_DICT           \
    }

/* The entry, or NULL; *abort_pu32 (may be NULL) then says whether the index or only the sub-index is missing. */
const od_entry_tst* od_find(const object_dictionary_tst* od_pst, uint32_t mlx_u32, uint32_t* abort_pu32);

/* Bytes of the variable in the order of the bus (little endian). */
void            od_get(const od_entry_tst* entry_pst, uint32_t offset_u32, uint8_t* data_pu8, uint32_t size_u32);
void            od_put(const od_entry_tst* entry_pst, uint32_t offset_u32, const uint8_t* data_pu8, uint32_t size_u32);

uint32_t        od_hook(struct co_node_tst* node_pst, const od_entry_tst* entry_pst, od_access_tst* access_pst, od_op_ten op_en);

/* Access of the application like over SDO, with the hooks. Up to 8 bytes; return 0 or an abort code. */
uint32_t        co_od_write(struct co_node_tst* node_pst, uint32_t mlx_u32, const void* number_pv, uint32_t size_u32);
uint32_t        co_od_read(struct co_node_tst* node_pst, uint32_t mlx_u32, void* number_pv, uint32_t size_u32);

/* Hook for integers with limits; the context is one of these. */
typedef struct od_limits_tst
{
    bool            signed_b;
    uint32_t        low_u32;        // int32_t when signed
    uint32_t        high_u32;
    od_hook_tpft    next_pft;       // called when the value is fine, or NULL
} od_limits_tst;

uint32_t        od_limits_hook(od_access_tst* access_pst);

/* Calls the function for every entry; stops and returns false when it does. */
typedef bool (*od_visit_tpft)(const od_entry_tst* entry_pst, void* context_pv);
bool            od_each(const object_dictionary_tst* od_pst, od_visit_tpft visit_pft, void* context_pv);

#endif
