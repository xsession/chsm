#ifndef CO_STORAGE_H
#define CO_STORAGE_H

#include "canopen.h"

/*
 * Store (0x1010) and restore (0x1011) parameters. Everything in the dictionary with OD_ATTR_STORE or OD_ATTR_PERSISTENT
 * goes into one image, with a checksum; the application brings the memory. The image is loaded at start and by reset
 * communication. After "restore" the defaults are there again with the next reset, except the OD_ATTR_PERSISTENT ones.
 *
 * Entry: sub-index, size and value of each object, so a firmware with more or fewer objects still takes what it knows.
 */

typedef struct co_storage_tst
{
    /* false: it did not work */
    bool        (*write)(struct co_storage_tst* self, const uint8_t* image_pu8, uint32_t size_u32);
    uint32_t    (*read)(struct co_storage_tst* self, uint8_t* image_pu8, uint32_t capacity_u32);    // bytes, 0: nothing there
    uint8_t*    buffer_pu8;                 // room for the image
    uint32_t    buffer_size_u32;
    void*       context_pv;                 // for the functions
    uint32_t    store_u32;                  // 0x1010:1, reads 1: stores on command
    uint32_t    restore_u32;                // 0x1011:1, reads 1: can restore
} co_storage_tst;

/* Returns the length of the image, 0 when the buffer is too small. */
uint32_t co_storage_pack(co_node_tst* node_pst, uint8_t* image_pu8, uint32_t capacity_u32, uint16_t attributes_u16);
bool     co_storage_unpack(co_node_tst* node_pst, const uint8_t* image_pu8, uint32_t size_u32);

bool     co_storage_load(co_node_tst* node_pst);
bool     co_storage_store(co_node_tst* node_pst);
bool     co_storage_restore(co_node_tst* node_pst);

/* Hook of 0x1010:1 and 0x1011:1, which are store_u32 and restore_u32 of the storage. */
uint32_t co_storage_hook(od_access_tst* access_pst);

#endif
