#include <string.h>
#include "co_emcy.h"
#include "co_emcy_functions.h"

/* flags of an error */
#define PRESENT     1u
#define UNSENT      2u      /* its frame waits */

void co_emcy_add(co_node_tst* node_pst, co_emcy_tst* self, const co_emcy_par_tst* defaults_pst)
{
    memset(self, 0, sizeof *self);
    self->defaults_pst = defaults_pst;
    node_pst->emcy_pst = self;
    co_service_add(node_pst, &self->super, co_emcy_top);
}

static void update_register(co_emcy_tst* self)
{
    uint8_t register_u8 = 0;

    for (uint8_t i = 0; i < CO_ERROR_MAX; i++)
    {
        if (self->errors_ast[i].flags_u8 & PRESENT) register_u8 |= self->errors_ast[i].register_u8 | CO_ERR_REG_GENERIC;
    }
    self->error_register_u8 = register_u8;
}

void co_emcy_set(co_emcy_tst* self, uint16_t code_u16, uint8_t register_u8, const uint8_t* info_pu8)
{
    co_error_tst* free_pst = NULL;

    for (uint8_t i = 0; i < CO_ERROR_MAX; i++)
    {
        co_error_tst* error_pst = &self->errors_ast[i];

        if ((error_pst->flags_u8 & PRESENT) && (error_pst->code_u16 == code_u16) &&
            (error_pst->info_au8[0] == (info_pu8 ? info_pu8[0] : 0))) return;
        if ((0 == error_pst->flags_u8) && !free_pst) free_pst = error_pst;
    }
    if (NULL == free_pst) return;

    *free_pst = (co_error_tst){.code_u16 = code_u16, .register_u8 = register_u8, .flags_u8 = PRESENT | UNSENT, .order_u16 = self->order_u16++};
    if (info_pu8) memcpy(free_pst->info_au8, info_pu8, 5);
    update_register(self);

    memmove(self->history_au32 + 1, self->history_au32, sizeof self->history_au32 - sizeof self->history_au32[0]);
    self->history_au32[0] = code_u16 | ((uint32_t)free_pst->info_au8[0] << 16) | ((uint32_t)free_pst->info_au8[1] << 24);
    if (self->history_count_u8 < CO_ERROR_HISTORY) self->history_count_u8++;
}

void co_emcy_clear(co_emcy_tst* self, uint16_t code_u16, uint8_t detail_u8)
{
    for (uint8_t i = 0; i < CO_ERROR_MAX; i++)
    {
        co_error_tst* error_pst = &self->errors_ast[i];

        if ((error_pst->flags_u8 & PRESENT) && (error_pst->code_u16 == code_u16) && (error_pst->info_au8[0] == detail_u8))
        {
            /* An error that was never sent goes without a word. */
            error_pst->flags_u8 = (error_pst->flags_u8 & UNSENT) ? 0 : UNSENT;
            error_pst->order_u16 = self->order_u16++;
            update_register(self);
        }
    }
}

uint32_t co_emcy_par_hook(od_access_tst* access_pst)
{
    const co_emcy_tst* self = access_pst->entry_pst->context_pv;

    if (OD_OP_CHECK == access_pst->op_en)
    {
        uint32_t new_u32 = co_u32(access_pst->data_pu8);
        uint32_t now_u32 = self->par_st.cob_id_u32;

        if (new_u32 & (CO_COB_EXTENDED | CO_COB_FLAG30)) return CO_SDO_ABORT_INVALID_VALUE;
        if (!(now_u32 & CO_COB_INVALID) && !(new_u32 & CO_COB_INVALID) && (CO_COB_ID(now_u32) != CO_COB_ID(new_u32)))
        {
            return CO_SDO_ABORT_INVALID_VALUE;
        }
    }

    return 0;
}

uint32_t co_emcy_history_hook(od_access_tst* access_pst)
{
    co_emcy_tst*    self = access_pst->entry_pst->context_pv;
    uint8_t         sub_u8 = access_pst->entry_pst->mlx_u32 & 0xFF;

    if (OD_OP_CHECK == access_pst->op_en) return access_pst->data_pu8[0] ? CO_SDO_ABORT_INVALID_VALUE : 0;
    if (OD_OP_WRITTEN == access_pst->op_en) memset(self->history_au32, 0, sizeof self->history_au32);
    if ((OD_OP_READ == access_pst->op_en) && (sub_u8 > self->history_count_u8)) return CO_SDO_ABORT_NO_DATA;

    return 0;
}

void emcy_reset(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_emcy_tst* self = (co_emcy_tst *)_self;

    self->par_st = *self->defaults_pst;
    self->par_st.cob_id_u32 = co_cob(self->par_st.cob_id_u32, CO_NODE(self)->node_id_u8);
    self->timer_u32 = 0;
    (void)e_pst;
}

static co_error_tst* waiting(co_emcy_tst* self)
{
    co_error_tst* first_pst = NULL;

    for (uint8_t i = 0; i < CO_ERROR_MAX; i++)
    {
        co_error_tst* error_pst = &self->errors_ast[i];

        if ((error_pst->flags_u8 & UNSENT) &&
            (!first_pst || ((uint16_t)(error_pst->order_u16 - first_pst->order_u16) & 0x8000))) first_pst = error_pst;
    }
    return first_pst;
}

bool emcy_waiting(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_emcy_tst* self = (co_emcy_tst *)_self;

    (void)e_pst;
    return co_is_talking(CO_NODE(self)) && waiting(self) && !(self->par_st.cob_id_u32 & CO_COB_INVALID);
}

void emcy_send(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_emcy_tst*    self = (co_emcy_tst *)_self;
    co_error_tst*   error_pst = waiting(self);
    uint8_t         data_au8[8] = {0};

    (void)e_pst;
    if (error_pst->flags_u8 & PRESENT)
    {
        co_put_u16(data_au8, error_pst->code_u16);
        memcpy(data_au8 + 3, error_pst->info_au8, 5);
    }
    else
    {
        co_put_u16(data_au8 + 3, error_pst->code_u16);      /* error reset: which one is gone */
    }
    data_au8[2] = self->error_register_u8;

    if (co_send_frame(self, CO_COB_ID(self->par_st.cob_id_u32), data_au8, 8)) error_pst->flags_u8 &= (uint8_t)~UNSENT;
    self->timer_u32 = self->par_st.inhibit_100us_u16;
}

void emcy_tick(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_emcy_tst* self = (co_emcy_tst *)_self;

    self->timer_u32 -= (self->timer_u32 < 10) ? self->timer_u32 : 10;
    (void)e_pst;
}

bool emcy_inhibit_over(chsm_tst *_self, const cevent_tst *e_pst)
{
    (void)e_pst;
    return 0 == ((co_emcy_tst *)_self)->timer_u32;
}

void emcy_frame(chsm_tst *_self, const cevent_tst *e_pst)
{
    co_emcy_tst*    self = (co_emcy_tst *)_self;
    uint8_t         data_au8[8];
    uint16_t        id_u16;
    bool            mine_b;
    CRF_SIG_VAR(SIG_CAN_FRAME, f_pst, e_pst);

    id_u16 = co_frame_id(f_pst);
    mine_b = self->par_st.listen_all_b && (id_u16 > CO_EMCY) && (id_u16 <= CO_EMCY + 127);
    for (uint8_t i = 0; i < self->par_st.consumer_count_u8; i++)
    {
        mine_b = mine_b || (CO_COB_ID(self->par_st.consumers_pu32[i]) && co_frame_is(f_pst, self->par_st.consumers_pu32[i]));
    }
    if (!mine_b || co_frame_rtr(f_pst) || (8 != co_frame_dlc(f_pst)) || !co_is_talking(CO_NODE(self))) return;

    co_frame_data(f_pst, data_au8);
    self->event_st = (co_emcy_event_tst){
        .super.sig = SIG_CANOPEN_EMCY,
        .node_id_u8 = ((id_u16 > CO_EMCY) && (id_u16 <= CO_EMCY + 127)) ? (uint8_t)(id_u16 - CO_EMCY) : 0,
        .cob_id_u16 = id_u16, .code_u16 = co_u16(data_au8), .register_u8 = data_au8[2]};
    memcpy(self->event_st.info_au8, data_au8 + 3, 5);
    CRF_EMIT(&self->event_st);
}
