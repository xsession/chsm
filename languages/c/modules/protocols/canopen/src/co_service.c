#include <string.h>
#include "canopen.h"
#include "co_emcy.h"

static void service_send(chsm_tst* self, const cevent_tst* e_pst)
{
    chsm_tst* node_pst = &CO_NODE(self)->super;

    node_pst->send(node_pst, e_pst);
}

void co_service_add(co_node_tst* node_pst, co_service_tst* service_pst, chsm_state_tpft top_pft)
{
    co_service_tst** link_ppst = &node_pst->services_pst;

    memset(&service_pst->super, 0, sizeof service_pst->super);
    service_pst->super.send = service_send;
    service_pst->super.state_handler_pft = top_pft;
    service_pst->top_pft = top_pft;
    service_pst->node_pst = node_pst;
    service_pst->next_pst = NULL;

    while (*link_ppst) link_ppst = &(*link_ppst)->next_pst;
    *link_ppst = service_pst;
}

uint32_t co_cob(uint32_t default_u32, uint8_t node_id_u8)
{
    return (default_u32 & CO_COB_PLUS_NODE) ? (default_u32 & ~CO_COB_PLUS_NODE) + node_id_u8 : default_u32;
}

void co_frame_data(const can_frame_tst* f_pst, uint8_t* data_pu8)
{
    co_put_u32(data_pu8, f_pst->mdl_un.all_u32);
    co_put_u32(data_pu8 + 4, f_pst->mdh_un.all_u32);
}

static bool send_frame(void* service_pv, can_frame_header_tun header_un, const uint8_t* data_pu8, uint8_t dlc_u8)
{
    co_service_tst* self = service_pv;
    uint8_t         data_au8[8] = {0};
    can_frame_tst*  f_pst = CRF_NEW(SIG_CAN_FRAME);

    if (NULL == f_pst) return false;

    if (NULL != data_pu8) memcpy(data_au8, data_pu8, dlc_u8);
    f_pst->header_un = header_un;
    f_pst->mdl_un.all_u32 = co_u32(data_au8);
    f_pst->mdh_un.all_u32 = co_u32(data_au8 + 4);
    CRF_EMIT(f_pst);

    return true;
}

bool co_send_frame(void* service_pv, uint16_t id_u16, const uint8_t* data_pu8, uint8_t dlc_u8)
{
    return send_frame(service_pv, CAN_HDR(id_u16, 0, dlc_u8), data_pu8, dlc_u8);
}

bool co_send_remote_request(void* service_pv, uint16_t id_u16, uint8_t dlc_u8)
{
    return send_frame(service_pv, CAN_HDR(id_u16, 1, dlc_u8), NULL, dlc_u8);
}

/* CRC-16-CCITT, start 0: block transfer and stored parameters */
uint16_t co_crc(uint16_t crc_u16, const uint8_t* data_pu8, uint32_t size_u32)
{
    while (size_u32--)
    {
        crc_u16 ^= (uint16_t)((uint16_t)*data_pu8++ << 8);
        for (uint8_t i = 0; i < 8; i++)
        {
            crc_u16 = (uint16_t)((crc_u16 & 0x8000) ? (crc_u16 << 1) ^ 0x1021 : crc_u16 << 1);
        }
    }

    return crc_u16;
}
