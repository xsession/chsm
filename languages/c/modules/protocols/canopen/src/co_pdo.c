#include <string.h>
#include "co_pdo.h"
#include "co_pdo_common.h"

bool co_pdo_exists(const co_pdo_tst* self)
{
    return 0 == (self->par_st.cob_id_u32 & CO_COB_INVALID);
}

static bool is_dummy(uint32_t map_u32)
{
    return (map_u32 >> 16) <= 7;
}

uint8_t co_pdo_bytes(uint32_t map_u32)
{
    return (uint8_t)((map_u32 & 0xFF) / 8);
}

/* One mapped object: 0 or the abort code */
static uint32_t check_object(const co_pdo_tst* self, uint32_t map_u32, const od_entry_tst** entry_ppst)
{
    uint16_t    needed_u16 = OD_ATTR_MAPPABLE | (self->transmit_b ? OD_ATTR_READ : OD_ATTR_WRITE);
    uint32_t    abort_u32;

    *entry_ppst = NULL;
    if ((0 == (map_u32 & 0xFF)) || (map_u32 & 7) || ((map_u32 & 0xFF) > 64)) return CO_SDO_ABORT_CANT_MAP_TO_PDO;
    if (is_dummy(map_u32)) return self->transmit_b ? CO_SDO_ABORT_CANT_MAP_TO_PDO : 0;

    *entry_ppst = od_find(CO_NODE(self)->config_st.od_pst, map_u32 >> 8, &abort_u32);
    if (abort_u32) return abort_u32;
    if ((needed_u16 != ((*entry_ppst)->flags_u16 & needed_u16)) || (co_pdo_bytes(map_u32) != (*entry_ppst)->size_u32)) return CO_SDO_ABORT_CANT_MAP_TO_PDO;

    return 0;
}

static uint32_t use_mapping(co_pdo_tst* self, uint8_t count_u8)
{
    uint32_t    abort_u32;
    uint8_t     size_u8 = 0;

    if (count_u8 > CO_PDO_MAX_OBJECTS) return CO_SDO_ABORT_PDO_LENGTH_LIMIT;

    for (uint8_t i = 0; i < count_u8; i++)
    {
        abort_u32 = check_object(self, self->par_st.map_au32[i], &self->entries_apst[i]);
        if (abort_u32) return abort_u32;
        size_u8 += co_pdo_bytes(self->par_st.map_au32[i]);
        if (size_u8 > 8) return CO_SDO_ABORT_PDO_LENGTH_LIMIT;
    }
    self->size_u8 = size_u8;

    return 0;
}

uint32_t co_pdo_par_hook(od_access_tst* access_pst)
{
    co_pdo_tst*     self = access_pst->entry_pst->context_pv;
    uint8_t         sub_u8 = access_pst->entry_pst->mlx_u32 & 0xFF;
    bool            mapping_b = 0 != ((access_pst->entry_pst->mlx_u32 >> 8) & 0x0200);
    const od_entry_tst*   entry_pst;
    uint32_t        new_u32;

    if (OD_OP_WRITTEN == access_pst->op_en)
    {
        co_raise(access_pst->node_pst, SIG_I_CANOPEN_NMT);      /* the machine looks at its parameters again */
        return 0;
    }
    if (OD_OP_CHECK != access_pst->op_en) return 0;

    if (mapping_b)
    {
        if (co_pdo_exists(self)) return CO_SDO_ABORT_UNSUPPORTED_ACCESS;
        if (0 == sub_u8) return use_mapping(self, access_pst->data_pu8[0]);
        if (self->par_st.map_count_u8) return CO_SDO_ABORT_UNSUPPORTED_ACCESS;
        return check_object(self, co_u32(access_pst->data_pu8), &entry_pst);
    }

    switch (sub_u8)
    {
        case 1:
            new_u32 = co_u32(access_pst->data_pu8);
            if (new_u32 & CO_COB_EXTENDED) return CO_SDO_ABORT_INVALID_VALUE;
            if (co_pdo_exists(self) && !(new_u32 & CO_COB_INVALID) && (CO_COB_ID(new_u32) != CO_COB_ID(self->par_st.cob_id_u32)))
            {
                return CO_SDO_ABORT_INVALID_VALUE;
            }
            /* identifiers that belong to other services */
            if (!(new_u32 & CO_COB_INVALID) && ((CO_COB_ID(new_u32) <= 0x180) || (CO_COB_ID(new_u32) >= 0x6E0) ||
                ((CO_COB_ID(new_u32) > 0x580) && (CO_COB_ID(new_u32) < 0x680)))) return CO_SDO_ABORT_INVALID_VALUE;
            return 0;

        case 2:
            new_u32 = access_pst->data_pu8[0];
            return ((new_u32 > 240) && (new_u32 < (self->transmit_b ? 252u : 254u))) ? CO_SDO_ABORT_INVALID_VALUE : 0;

        case 3:
            return (self->transmit_b && co_pdo_exists(self)) ? CO_SDO_ABORT_UNSUPPORTED_ACCESS : 0;

        case 6:
            return co_pdo_exists(self) ? CO_SDO_ABORT_UNSUPPORTED_ACCESS : (access_pst->data_pu8[0] > 240) ? CO_SDO_ABORT_INVALID_VALUE : 0;

        default:
            return 0;
    }
}

static void add(co_node_tst* node_pst, co_pdo_tst* self, const co_pdo_par_tst* defaults_pst, chsm_state_tpft top_pft, bool transmit_b)
{
    bool on_change_b = self->on_change_b;

    memset(self, 0, sizeof *self);
    self->on_change_b = on_change_b;
    self->transmit_b = transmit_b;
    self->defaults_pst = defaults_pst;
    co_service_add(node_pst, &self->super, top_pft);
}

void co_tpdo_add(co_node_tst* node_pst, co_pdo_tst* self, const co_pdo_par_tst* defaults_pst)
{
    add(node_pst, self, defaults_pst, co_tpdo_top, true);
}

void co_rpdo_add(co_node_tst* node_pst, co_pdo_tst* self, const co_pdo_par_tst* defaults_pst)
{
    add(node_pst, self, defaults_pst, co_rpdo_top, false);
}

void co_pdo_reset(co_pdo_tst* self)
{
    self->par_st = *self->defaults_pst;
    self->par_st.cob_id_u32 = co_cob(self->par_st.cob_id_u32, CO_NODE(self)->node_id_u8);
}

void co_pdo_begin(co_pdo_tst* self)
{
    self->event_timer_u32 = 0;
    self->sync_count_u8 = 0;
    self->requested_b = false;
    self->received_b = false;
    self->wait_start_b = 0 != self->par_st.sync_start_u8;
    if (use_mapping(self, self->par_st.map_count_u8)) self->size_u8 = 0;
}

bool co_pdo_works(const co_pdo_tst* self)
{
    return co_pdo_exists(self) && self->par_st.map_count_u8 && co_is_operational(CO_NODE(self));
}
