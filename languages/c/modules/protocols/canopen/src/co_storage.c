#include <string.h>
#include "co_storage.h"

#define IMAGE_MAGIC 0x31504F43u     /* "COP1" */
#define HEAD        8u              /* magic, checksum, node id, 0 */

typedef struct pack_tst
{
    co_node_tst*    node_pst;
    uint8_t*        image_pu8;
    uint32_t        capacity_u32;
    uint32_t        size_u32;
    uint16_t        attributes_u16;
} pack_tst;

static bool pack_entry(const od_entry_tst* entry_pst, void* context_pv)
{
    pack_tst*   self = context_pv;
    uint8_t*    to_pu8 = self->image_pu8 + self->size_u32;

    if ((0 == (entry_pst->flags_u16 & self->attributes_u16)) || (entry_pst->flags_u16 & OD_ATTR_DOMAIN) || (entry_pst->size_u32 > 0xFFFF)) return true;
    if (entry_pst->size_u32 + 6 > self->capacity_u32 - self->size_u32)
    {
        self->size_u32 = 0;
        return false;
    }
    co_put_u32(to_pu8, entry_pst->mlx_u32);
    co_put_u16(to_pu8 + 4, (uint16_t)entry_pst->size_u32);
    od_get(entry_pst, 0, to_pu8 + 6, entry_pst->size_u32);
    self->size_u32 += entry_pst->size_u32 + 6;
    return true;
}

uint32_t co_storage_pack(co_node_tst* node_pst, uint8_t* image_pu8, uint32_t capacity_u32, uint16_t attributes_u16)
{
    pack_tst self = {node_pst, image_pu8, capacity_u32, HEAD, attributes_u16};

    if (capacity_u32 < HEAD) return 0;
    if (!od_each(node_pst->config_st.od_pst, pack_entry, &self)) return 0;

    co_put_u32(image_pu8, IMAGE_MAGIC);
    image_pu8[6] = node_pst->config_st.node_id_u8;
    image_pu8[7] = 0;
    co_put_u16(image_pu8 + 4, co_crc(0, image_pu8 + 6, self.size_u32 - 6));

    return self.size_u32;
}

bool co_storage_unpack(co_node_tst* node_pst, const uint8_t* image_pu8, uint32_t size_u32)
{
    if ((size_u32 < HEAD) || (IMAGE_MAGIC != co_u32(image_pu8)) || (co_u16(image_pu8 + 4) != co_crc(0, image_pu8 + 6, size_u32 - 6))) return false;

    for (uint32_t at_u32 = HEAD; at_u32 + 6 <= size_u32;)
    {
        uint32_t            length_u32 = co_u16(image_pu8 + at_u32 + 4);
        const od_entry_tst* entry_pst = od_find(node_pst->config_st.od_pst, co_u32(image_pu8 + at_u32), NULL);

        if (at_u32 + 6 + length_u32 > size_u32) return false;
        if (entry_pst && (entry_pst->size_u32 == length_u32) && (entry_pst->flags_u16 & (OD_ATTR_STORE | OD_ATTR_PERSISTENT)))
        {
            od_put(entry_pst, 0, image_pu8 + at_u32 + 6, length_u32);
        }
        at_u32 += 6 + length_u32;
    }

    return true;
}

bool co_storage_load(co_node_tst* node_pst)
{
    co_storage_tst* self = node_pst->config_st.storage_pst;
    uint32_t        size_u32;

    if (NULL == self) return false;
    /* 0x1010:1 and 0x1011:1 read 1 when the device can do it on command */
    self->store_u32 = self->write ? 1 : 0;
    self->restore_u32 = self->write ? 1 : 0;
    if (NULL == self->read) return false;
    size_u32 = self->read(self, self->buffer_pu8, self->buffer_size_u32);

    return (size_u32 <= self->buffer_size_u32) && co_storage_unpack(node_pst, self->buffer_pu8, size_u32);
}

static bool save(co_node_tst* node_pst, uint16_t attributes_u16)
{
    co_storage_tst* self = node_pst->config_st.storage_pst;
    uint32_t        size_u32;

    if ((NULL == self) || (NULL == self->write)) return false;
    size_u32 = co_storage_pack(node_pst, self->buffer_pu8, self->buffer_size_u32, attributes_u16);

    return size_u32 && self->write(self, self->buffer_pu8, size_u32);
}

bool co_storage_store(co_node_tst* node_pst)
{
    return save(node_pst, OD_ATTR_STORE | OD_ATTR_PERSISTENT);
}

bool co_storage_restore(co_node_tst* node_pst)
{
    return save(node_pst, OD_ATTR_PERSISTENT);
}

uint32_t co_storage_hook(od_access_tst* access_pst)
{
    co_storage_tst* self = access_pst->node_pst->config_st.storage_pst;
    bool            store_b = 0x1010 == ((access_pst->entry_pst->mlx_u32 >> 8) & 0xFFFF);
    uint32_t        signature_u32;

    if (OD_OP_WRITTEN == access_pst->op_en)
    {
        *(uint32_t *)access_pst->entry_pst->addr_u = 1;     /* reads as what it can do, not as the signature */
        return 0;
    }
    if (OD_OP_CHECK != access_pst->op_en) return 0;

    signature_u32 = co_u32(access_pst->data_pu8);
    if (signature_u32 != (store_b ? 0x65766173u : 0x64616F6Cu)) return CO_SDO_ABORT_STORE_ERROR;     /* "save", "load" */
    if ((NULL == self) || (NULL == self->write)) return CO_SDO_ABORT_LOCAL_STORE_ERROR;

    return (store_b ? co_storage_store(access_pst->node_pst) : co_storage_restore(access_pst->node_pst)) ? 0 : CO_SDO_ABORT_HW_ERROR;
}
