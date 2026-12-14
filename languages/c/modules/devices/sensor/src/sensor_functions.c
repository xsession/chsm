#include "sensor_functions.h"

#include <stddef.h>
#include <string.h>

#define SELF sensor_tst *self = (sensor_tst *)_self; (void)e_pst

static const sensor_step_tst *step(const sensor_tst *self)
{
    if (NULL == self->sequence_pst || self->step_u8 >= self->sequence_pst->cnt_u8) return NULL;

    return &self->sequence_pst->step_ast[self->step_u8];
}

static void transfer(sensor_tst *self)
{
    const sensor_step_tst*  step_pst = step(self);
    const sensor_chip_tst*  chip_pst = self->config_st.chip_pst;

    self->timer_ms_u32 = 0;
    self->pausing_b = false;

    if (NULL == step_pst) return;

    if (0 == step_pst->tx_len_u8 && 0 == step_pst->rx_len_u16)
    {
        self->pausing_b = true;
        return;
    }

    uint8_t*    answer_pu8 = self->scratch_au8;
    uint16_t    room_u16 = sizeof(self->scratch_au8);

    if (SENSOR_INTO_CAL == step_pst->into_en)
    {
        answer_pu8 = self->config_st.buffer_pu8 + self->cal_cnt_u16;
        room_u16 = chip_pst->cal_size_u16 - self->cal_cnt_u16;
    }
    else if (SENSOR_INTO_DATA == step_pst->into_en)
    {
        answer_pu8 = self->config_st.buffer_pu8 + chip_pst->cal_size_u16 + self->data_cnt_u16;
        room_u16 = chip_pst->data_size_u16 - self->data_cnt_u16;
    }

    self->busy_b = true;

    if (0 == chip_pst->address_u8)
    {
        uint16_t len_u16 = step_pst->tx_len_u8 + step_pst->rx_len_u16;

        if (len_u16 > sizeof(self->tx_au8) || step_pst->rx_len_u16 > room_u16)
        {
            self->wrong_chip_b = true;      // A mistake in the chip's description
            return;
        }
        memset(self->tx_au8, 0, sizeof(self->tx_au8));
        memcpy(self->tx_au8, step_pst->tx_pu8, step_pst->tx_len_u8);
        self->spi_st.super.sig = SIG_SPI_MASTER_TRANSACTION;
        self->spi_st.slave_idx_u8 = self->config_st.slave_idx_u8;
        self->spi_st.len_u16 = len_u16;
        self->spi_st.target_q_pst = (cqueue_tst *)self;
        self->spi_st.tx_data_pu8 = self->tx_au8;
        self->spi_st.rx_data_pu8 = self->scratch_au8;
        CRF_EMIT(&self->spi_st);
        return;
    }

    if (step_pst->rx_len_u16 > room_u16)
    {
        self->wrong_chip_b = true;
        return;
    }
    self->i2c_st.super.sig = 0 == step_pst->rx_len_u16 ? SIG_I2C_W_TRANSACTION :
                             0 == step_pst->tx_len_u8 ? SIG_I2C_R_TRANSACTION : SIG_I2C_WR_TRANSACTION;
    self->i2c_st.slave_addr_u16 = self->config_st.address_u8 ? self->config_st.address_u8 : chip_pst->address_u8;
    self->i2c_st.write_cnt_u16 = step_pst->tx_len_u8;
    self->i2c_st.read_cnt_u16 = step_pst->rx_len_u16;
    self->i2c_st.target_q_pst = (cqueue_tst *)self;
    self->i2c_st.write_data_pu8 = (uint8_t *)step_pst->tx_pu8;
    self->i2c_st.read_data_pu8 = answer_pu8;
    CRF_EMIT(&self->i2c_st);
}

static void next(sensor_tst *self)
{
    self->step_u8++;
    self->waited_ms_u32 = 0;
    self->error_cnt_u8 = 0;
    transfer(self);
}

static void report(sensor_tst *self, signal_t sig)
{
    sensor_event_tst *event_pst = CRF_NEW_EVENT(sensor_event_tst, sig);

    if (NULL == event_pst) return;

    event_pst->id_u16 = self->config_st.id_u16;
    event_pst->sensor_pst = self;
    CRF_EMIT(event_pst);
}

void sensor_init(chsm_tst *_self, const cevent_tst *e_pst)
{
    SELF;

    self->online_b = false;
    self->valid_b = false;
    self->busy_b = false;
    self->retry_ms_u32 = self->config_st.chip_pst->power_up_ms_u16;
}

/* Offline: the first try comes after the chip's power-up time, the next ones every SENSOR_RETRY_MS. */
void sensor_wait_retry(chsm_tst *_self, const cevent_tst *e_pst)
{
    SELF;

    self->timer_ms_u32 = 0;
    self->sequence_pst = NULL;
    self->error_cnt_u8 = 0;
    self->wrong_chip_b = false;
}

bool sensor_retry_due(chsm_tst *_self, const cevent_tst *e_pst)
{
    SELF;

    if (self->timer_ms_u32 < self->retry_ms_u32) return false;

    self->retry_ms_u32 = SENSOR_RETRY_MS;
    self->cal_cnt_u16 = 0;
    return true;
}

void sensor_begin(chsm_tst *_self, const cevent_tst *e_pst, sensor_job_ten job_en)
{
    SELF;

    self->sequence_pst = &self->config_st.chip_pst->job_ast[job_en];
    self->step_u8 = 0;
    self->error_cnt_u8 = 0;
    self->waited_ms_u32 = 0;
    self->data_cnt_u16 = 0;
    if (SENSOR_MEASURE == job_en)
    {
        self->since_ms_u32 = 0;
    }
    transfer(self);
}

void sensor_rest(chsm_tst *_self, const cevent_tst *e_pst)
{
    SELF;

    self->sequence_pst = NULL;
    self->busy_b = false;
}

void sensor_tick(chsm_tst *_self, const cevent_tst *e_pst)
{
    SELF;

    self->timer_ms_u32++;
    self->since_ms_u32++;
    self->waited_ms_u32++;

    const sensor_step_tst *step_pst = step(self);

    if (NULL == step_pst || self->busy_b) return;

    if (self->pausing_b)
    {
        if (self->timer_ms_u32 > step_pst->pause_ms_u16)        // A tick can come right after the transfer
        {
            next(self);
        }
    }
    else if (self->timer_ms_u32 >= SENSOR_REPEAT_MS)
    {
        transfer(self);
    }
}

void sensor_step_done(chsm_tst *_self, const cevent_tst *e_pst)
{
    SELF;

    const sensor_step_tst *step_pst = step(self);

    if (NULL == step_pst || !self->busy_b) return;

    self->busy_b = false;
    self->timer_ms_u32 = 0;

    const uint8_t *answer_pu8 = self->i2c_st.read_data_pu8;

    if (0 == self->config_st.chip_pst->address_u8)
    {
        answer_pu8 = self->scratch_au8 + step_pst->tx_len_u8;
        if (SENSOR_INTO_NOTHING != step_pst->into_en)
        {
            uint16_t at_u16 = SENSOR_INTO_CAL == step_pst->into_en ? self->cal_cnt_u16
                                                                   : self->config_st.chip_pst->cal_size_u16 + self->data_cnt_u16;
            memcpy(self->config_st.buffer_pu8 + at_u16, answer_pu8, step_pst->rx_len_u16);
        }
    }

    if (step_pst->mask_u8)
    {
        uint8_t got_u8 = answer_pu8[step_pst->at_u8] & step_pst->mask_u8;

        if (got_u8 != step_pst->value_u8 && (0 == step_pst->or_value_u8 || got_u8 != step_pst->or_value_u8))
        {
            if (self->waited_ms_u32 >= step_pst->patience_ms_u16)
            {
                self->wrong_chip_b = true;
            }
            return;                                             // sensor_tick() repeats the transfer
        }
    }

    if (SENSOR_INTO_CAL == step_pst->into_en) self->cal_cnt_u16 += step_pst->rx_len_u16;
    if (SENSOR_INTO_DATA == step_pst->into_en) self->data_cnt_u16 += step_pst->rx_len_u16;

    if (step_pst->pause_ms_u16)
    {
        self->pausing_b = true;
        return;
    }
    next(self);
}

/* The chip did not acknowledge. Some do that while they are busy, so it is tried again. */
void sensor_step_failed(chsm_tst *_self, const cevent_tst *e_pst)
{
    SELF;

    self->busy_b = false;
    self->timer_ms_u32 = 0;
    self->error_cnt_u8++;
}

bool sensor_sequence_done(chsm_tst *_self, const cevent_tst *e_pst)
{
    SELF;

    return NULL != self->sequence_pst && self->step_u8 >= self->sequence_pst->cnt_u8;
}

bool sensor_broken(chsm_tst *_self, const cevent_tst *e_pst)
{
    SELF;

    return self->wrong_chip_b || self->error_cnt_u8 >= SENSOR_MAX_ERRORS || (self->busy_b && self->timer_ms_u32 > SENSOR_ANSWER_MS);
}

bool sensor_period_over(chsm_tst *_self, const cevent_tst *e_pst)
{
    SELF;

    return self->config_st.period_ms_u32 && self->since_ms_u32 >= self->config_st.period_ms_u32;
}

void sensor_publish(chsm_tst *_self, const cevent_tst *e_pst)
{
    SELF;

    const uint8_t*  cal_pu8 = self->config_st.buffer_pu8;
    float           value_af32[SENSOR_MAX_VALUES] = {0};

    if (!self->config_st.chip_pst->decode(cal_pu8, cal_pu8 + self->config_st.chip_pst->cal_size_u16, value_af32))
    {
        self->invalid_cnt_u32++;
        self->valid_b = false;
        return;
    }
    memcpy(self->value_af32, value_af32, sizeof(value_af32));
    self->valid_b = true;
    self->measured_cnt_u32++;
    report(self, SIG_SENSOR_VALUES);
}

void sensor_report_online(chsm_tst *_self, const cevent_tst *e_pst)
{
    SELF;

    if (self->online_b) return;                                 // Only woken up

    self->online_b = true;
    report(self, SIG_SENSOR_ONLINE);
}

void sensor_report_offline(chsm_tst *_self, const cevent_tst *e_pst)
{
    SELF;

    self->busy_b = false;
    self->valid_b = false;
    if (!self->online_b) return;                                // It never answered

    self->online_b = false;
    report(self, SIG_SENSOR_OFFLINE);
}
