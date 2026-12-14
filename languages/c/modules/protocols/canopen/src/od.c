#include <stddef.h>
#include <string.h>
#include "canopen.h"

#define CO_OD_MAX_RECURSION_LEVEL 4

static const od_entry_tst* find(const object_dictionary_tst* od_pst, uint32_t mlx_u32, bool* index_pb, uint8_t level_u8)
{
    if ((NULL == od_pst) || (level_u8 >= CO_OD_MAX_RECURSION_LEVEL)) return NULL;

    for (const od_entry_tst* entry_pst = od_pst->objects_ast; entry_pst->size_u32; entry_pst++)
    {
        if (entry_pst->flags_u16 & OD_ATTR_OBJECT_DICT)
        {
            const od_entry_tst* inner_pst = find((const object_dictionary_tst *)entry_pst->addr_u, mlx_u32, index_pb, level_u8 + 1);

            if (NULL != inner_pst) return inner_pst;
        }
        else if (mlx_u32 == entry_pst->mlx_u32)
        {
            return entry_pst;
        }
        else if ((mlx_u32 >> 8) == (entry_pst->mlx_u32 >> 8))
        {
            *index_pb = true;
        }
    }

    return NULL;
}

const od_entry_tst* od_find(const object_dictionary_tst* od_pst, uint32_t mlx_u32, uint32_t* abort_pu32)
{
    bool            index_b = false;
    const od_entry_tst*   entry_pst = find(od_pst, mlx_u32, &index_b, 0);

    if (NULL != abort_pu32)
    {
        *abort_pu32 = (NULL == od_pst) ? CO_SDO_ABORT_NO_OBJ_DICT :
                      (NULL != entry_pst) ? 0 :
                      index_b ? CO_SDO_ABORT_SUBINDEX_NOT_EXISTS : CO_SDO_ABORT_OBJECT_NOT_FOUND;
    }

    return entry_pst;
}

static bool each(const object_dictionary_tst* od_pst, od_visit_tpft visit_pft, void* context_pv, uint8_t level_u8)
{
    if ((NULL == od_pst) || (level_u8 >= CO_OD_MAX_RECURSION_LEVEL)) return true;

    for (const od_entry_tst* entry_pst = od_pst->objects_ast; entry_pst->size_u32; entry_pst++)
    {
        if (entry_pst->flags_u16 & OD_ATTR_OBJECT_DICT)
        {
            if (!each((const object_dictionary_tst *)entry_pst->addr_u, visit_pft, context_pv, level_u8 + 1)) return false;
        }
        else if (!visit_pft(entry_pst, context_pv))
        {
            return false;
        }
    }

    return true;
}

bool od_each(const object_dictionary_tst* od_pst, od_visit_tpft visit_pft, void* context_pv)
{
    return each(od_pst, visit_pft, context_pv, 0);
}

/*
 * Numbers are read and written as a whole, so an interrupt never sees half of one and the byte order of the processor
 * does not matter. 8 byte numbers are two halves, with the low one first only on little endian processors.
 */
static bool big_endian(void)
{
    const uint16_t one_u16 = 1;

    return 0 == *(const uint8_t *)&one_u16;
}

static uintptr_t half(const od_entry_tst* entry_pst, uint32_t part_u32)
{
    return entry_pst->addr_u + 4 * (big_endian() ? 1 - part_u32 : part_u32);
}

void od_get(const od_entry_tst* entry_pst, uint32_t offset_u32, uint8_t* data_pu8, uint32_t size_u32)
{
    uint8_t value_au8[8];

    if (!(entry_pst->flags_u16 & OD_ATTR_NUMBER) && (2 != entry_pst->size_u32) && (4 != entry_pst->size_u32))
    {
        memcpy(data_pu8, (const uint8_t *)entry_pst->addr_u + offset_u32, size_u32);
        return;
    }

    switch (entry_pst->size_u32)
    {
        case 1:  value_au8[0] = *(const uint8_t *)entry_pst->addr_u; break;
        case 2:  co_put_u16(value_au8, *(const uint16_t *)entry_pst->addr_u); break;
        case 4:  co_put_u32(value_au8, *(const uint32_t *)entry_pst->addr_u); break;
        case 8:
            co_put_u32(value_au8, *(const uint32_t *)half(entry_pst, 0));
            co_put_u32(value_au8 + 4, *(const uint32_t *)half(entry_pst, 1));
            break;
        default: return;
    }

    memcpy(data_pu8, value_au8 + offset_u32, size_u32);
}

void od_put(const od_entry_tst* entry_pst, uint32_t offset_u32, const uint8_t* data_pu8, uint32_t size_u32)
{
    if ((size_u32 != entry_pst->size_u32) || ((entry_pst->flags_u16 & OD_ATTR_STRING) && (size_u32 <= 8)))
    {
        memcpy((uint8_t *)entry_pst->addr_u + offset_u32, data_pu8, size_u32);
        return;
    }

    if ((2 == size_u32) && (0 == (entry_pst->addr_u & 1)))
    {
        *(uint16_t *)entry_pst->addr_u = co_u16(data_pu8);
    }
    else if ((4 == size_u32) && (0 == (entry_pst->addr_u & 3)))
    {
        *(uint32_t *)entry_pst->addr_u = co_u32(data_pu8);
    }
    else if ((8 == size_u32) && (entry_pst->flags_u16 & OD_ATTR_NUMBER))
    {
        *(uint32_t *)half(entry_pst, 0) = co_u32(data_pu8);
        *(uint32_t *)half(entry_pst, 1) = co_u32(data_pu8 + 4);
    }
    else
    {
        memcpy((uint8_t *)entry_pst->addr_u, data_pu8, size_u32);
    }
}

uint32_t od_hook(co_node_tst* node_pst, const od_entry_tst* entry_pst, od_access_tst* access_pst, od_op_ten op_en)
{
    if (NULL == entry_pst->hook_pft)
    {
        return (entry_pst->flags_u16 & OD_ATTR_DOMAIN) ? CO_SDO_ABORT_UNSUPPORTED_ACCESS : 0;
    }

    access_pst->node_pst = node_pst;
    access_pst->entry_pst = entry_pst;
    access_pst->op_en = op_en;

    return entry_pst->hook_pft(access_pst);
}

static void swap(uint8_t* data_pu8, uint32_t size_u32)
{
    if (!big_endian()) return;

    for (uint32_t i = 0; i < size_u32 / 2; i++)
    {
        uint8_t keep_u8 = data_pu8[i];
        data_pu8[i] = data_pu8[size_u32 - 1 - i];
        data_pu8[size_u32 - 1 - i] = keep_u8;
    }
}

uint32_t co_od_write(co_node_tst* node_pst, uint32_t mlx_u32, const void* number_pv, uint32_t size_u32)
{
    uint32_t        abort_u32;
    uint8_t         data_au8[8];
    const od_entry_tst*   entry_pst = od_find(node_pst->config_st.od_pst, mlx_u32, &abort_u32);
    od_access_tst   access_st = {.data_pu8 = data_au8, .size_u32 = size_u32};

    if (abort_u32) return abort_u32;
    if ((size_u32 != entry_pst->size_u32) || (size_u32 > 8)) return CO_SDO_ABORT_LENGTH_MISMATCH;

    memcpy(data_au8, number_pv, size_u32);
    swap(data_au8, size_u32);
    abort_u32 = od_hook(node_pst, entry_pst, &access_st, OD_OP_CHECK);
    if (abort_u32) return abort_u32;

    od_put(entry_pst, 0, data_au8, size_u32);

    return od_hook(node_pst, entry_pst, &access_st, OD_OP_WRITTEN);
}

uint32_t co_od_read(co_node_tst* node_pst, uint32_t mlx_u32, void* number_pv, uint32_t size_u32)
{
    uint32_t        abort_u32;
    const od_entry_tst*   entry_pst = od_find(node_pst->config_st.od_pst, mlx_u32, &abort_u32);
    od_access_tst   access_st = {.size_u32 = size_u32};

    if (abort_u32) return abort_u32;
    if ((size_u32 != entry_pst->size_u32) || (size_u32 > 8)) return CO_SDO_ABORT_LENGTH_MISMATCH;

    abort_u32 = od_hook(node_pst, entry_pst, &access_st, OD_OP_READ);
    if (abort_u32) return abort_u32;

    od_get(entry_pst, 0, number_pv, size_u32);
    swap(number_pv, size_u32);

    return 0;
}

uint32_t od_limits_hook(od_access_tst* access_pst)
{
    const od_limits_tst*    limits_pst = access_pst->entry_pst->context_pv;
    uint32_t                value_u32 = 0;

    if (OD_OP_CHECK == access_pst->op_en)
    {
        for (uint8_t i = 0; (i < access_pst->size_u32) && (i < 4); i++) value_u32 |= (uint32_t)access_pst->data_pu8[i] << (8 * i);
        if (limits_pst->signed_b)
        {
            uint8_t shift_u8 = (uint8_t)(32 - 8 * access_pst->size_u32);
            int32_t value_s32 = (int32_t)(value_u32 << shift_u8) >> shift_u8;

            if (value_s32 > (int32_t)limits_pst->high_u32) return CO_SDO_ABORT_VALUE_TOO_HIGH;
            if (value_s32 < (int32_t)limits_pst->low_u32) return CO_SDO_ABORT_VALUE_TOO_LOW;
        }
        else
        {
            if (value_u32 > limits_pst->high_u32) return CO_SDO_ABORT_VALUE_TOO_HIGH;
            if (value_u32 < limits_pst->low_u32) return CO_SDO_ABORT_VALUE_TOO_LOW;
        }
    }

    return limits_pst->next_pft ? limits_pst->next_pft(access_pst) : 0;
}
