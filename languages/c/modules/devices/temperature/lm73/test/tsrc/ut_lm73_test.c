/*
 * The driver talks to the real I2C master, and that to a mock of the I2C hardware with one sensor on the bus.
 * One tick is 10 ms and moves one byte.
 */

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include <stdlib.h>
#include <stdio.h>
#include "unity_fixture.h"
#include "crf.h"
#include "cbits.h"
#include "ut_i2c_driver_mock.h"
#include "i2c_master.h"
#include "lm73.h"
#include "lm73_regs.h"
#include "cevent.h"
#include "sys_if.h"

TEST_GROUP(lm73);

ut_i2c_driver_mock_tst  drv_mock_st;
i2c_driver_if_tst*      drv_pst = (i2c_driver_if_tst *)&drv_mock_st;

const cevent_tst*		i2c_master_events_apst[8];
i2c_master_tst			i2c_master_st;

const cevent_tst*		lm73_events_apst[8];
lm73_tst				lm73_st;


lm73_tst *self = 		&lm73_st; // CRF_SEND_FUNC and the macros of the module use this name

chsm_tst*				hsm_apst[] = {
	(chsm_tst*)(&i2c_master_st),
	(chsm_tst*)(&lm73_st),
	NULL};

uint8_t 				pool_buff_au8[1024];
cpool_tst				pool_ast[1];

crf_tst					crf;

const cevent_tst*       events_apst[4];
cqueue_tst              q_st;

const cevent_tst		tick_10ms_st = {.sig = SIG_SYS_TICK_10ms};

static void tick_ms(uint32_t tick_cnt_u32)
{
	while(tick_cnt_u32--)
	{
		drv_mock_st.tick(&drv_mock_st);

		CRF_POST(&tick_10ms_st, &lm73_st);

		while(CRF_STEP())
		{
		}
	}
}

void lm73_send(chsm_tst *self, const cevent_tst *e_pst)
{
	switch(e_pst->sig)
	{
		case SIG_LM73_TEMP:
		case SIG_LM73_ONLINE:
		case SIG_LM73_OFFLINE:
			CRF_POST(e_pst, &q_st);
			break;

		default:
			CRF_POST(e_pst, &i2c_master_st);
	}
}


static uint16_t			bus_reset_cnt_u16;

static void count_bus_reset(i2c_driver_if_tst *self)
{
	(void)self;
	bus_reset_cnt_u16++;
}

TEST_SETUP(lm73)
{
    memset(events_apst, 0, sizeof(events_apst));
    memset(&q_st, 0, sizeof(q_st));
    memset(&drv_mock_st, 0, sizeof(drv_mock_st));
    memset(&i2c_master_st, 0, sizeof(i2c_master_st));
    memset(&crf, 0, sizeof(crf));
    memset(&i2c_master_events_apst, 0, sizeof(i2c_master_events_apst));
    memset(&pool_buff_au8, 0, sizeof(pool_buff_au8));
    memset(&pool_ast, 0, sizeof(pool_ast));
    memset(&lm73_st, 0, sizeof(lm73_st));

	cpool_init(pool_ast+0, pool_buff_au8, 24, 16);

    cqueue_init(&q_st, events_apst, 4);

    ut_i2c_driver_mock_init(&drv_mock_st);
	drv_mock_st.intf_st.reset_slave_comm = count_bus_reset;
	bus_reset_cnt_u16 = 0;

	i2c_master_st.config_st.driver_pst = drv_pst;
	chsm_ctor(&i2c_master_st.super, i2c_master_top, i2c_master_events_apst, 4, 4);
	chsm_ctor(&lm73_st.super, lm73_top, lm73_events_apst, 8, 0);
	
	lm73_st.config_st = (lm73_cfg_tst){
		.address_u8 = 			LM73_0_I2C_FLOAT,
		.id_u16 = 				0xabcd,
		.period_ms_u16 = 		LM73_READ_PERIOD_VALUE,
		.max_error_cnt_u16 = 	LM73_MAX_ERROR_COUNT_VALUE
		};

	CRF_SEND_FUNC(&lm73_st) = lm73_send;

	crf_init(&crf, hsm_apst, pool_ast, 1);
	chsm_init((chsm_tst *)&i2c_master_st);
	chsm_init((chsm_tst *)&lm73_st);
}

TEST_TEAR_DOWN(lm73)
{
}

/* The next event the driver sent to the application, NULL if there is none. */
static const cevent_tst* next_event(void)
{
	return q_st.get(&q_st);
}

static void expect_status(signal_t sig)
{
	const lm73_status_tst* s_pst = (const lm73_status_tst*)next_event();

	TEST_ASSERT_NOT_NULL(s_pst);
	TEST_ASSERT_EQUAL(sig, s_pst->super.sig);
	TEST_ASSERT_EQUAL_HEX16(0xabcd, s_pst->id_u16);
	CRF_GC(s_pst);
}

static void expect_temp(int32_t temp_C_i32)
{
	const lm73_temp_tst* t_pst = (const lm73_temp_tst*)next_event();

	TEST_ASSERT_NOT_NULL(t_pst);
	TEST_ASSERT_EQUAL(SIG_LM73_TEMP, t_pst->super.sig);
	TEST_ASSERT_EQUAL_INT32(temp_C_i32, t_pst->temp_C_i32);
	TEST_ASSERT_EQUAL_HEX16(0xabcd, t_pst->id_u16);
	CRF_GC(t_pst);
}

/* What the sensor answers, in the order it is read. */
static i2c_mock_slave_device_tst dev_st;

static void connect_sensor(uint8_t id_low_u8)
{
	dev_st = (i2c_mock_slave_device_tst){
		.address_u8 = LM73_0_I2C_FLOAT,
		.nack_idx_u16 = 255,
		.tx_data_au8 = {LM73_ID_REG_VALUE >> 8, id_low_u8,
						0xf3, 0x80,		// -25 °C
						0x0c, 0x80}		// +25 °C
	};

	drv_mock_st.slave_pst = &dev_st;
}

/* Until the first temperature was read, but not yet the second one. */
#define START_TICKS		40

/* Nothing is on the bus: no event. */
TEST(lm73, no_sensor)
{
	drv_mock_st.slave_count_u16 = 0;

	tick_ms(100);

	TEST_ASSERT_NULL(next_event());
	TEST_ASSERT_FALSE(lm73_st.valid_b);
}

/* The ID is right: the driver sets the sensor up, goes online and reads. */
TEST(lm73, start)
{
	const uint8_t expected_au8[] = {
		LM73_REG_ID,
		LM73_REG_CONFIG, LM73_POWER_OFF,
		LM73_REG_CTRLSTATUS, LM73_RESOLUTION_14BIT,
		LM73_REG_CONFIG, LM73_POWER_ON,
		LM73_REG_TEMPERATURE};

	connect_sensor(LM73_ID_REG_VALUE & 0xff);
	tick_ms(START_TICKS);

	expect_status(SIG_LM73_ONLINE);
	expect_temp(-25000);
	TEST_ASSERT_NULL(next_event());
	TEST_ASSERT_TRUE(lm73_st.valid_b);

	TEST_ASSERT_EQUAL(sizeof(expected_au8), dev_st.rx_idx_u16);
	TEST_ASSERT_EQUAL_HEX8_ARRAY(expected_au8, dev_st.rx_data_au8, sizeof(expected_au8));
}

/* The temperature comes again after the read period. */
TEST(lm73, read_temp_twice)
{
	connect_sensor(LM73_ID_REG_VALUE & 0xff);
	tick_ms(START_TICKS);
	expect_status(SIG_LM73_ONLINE);
	expect_temp(-25000);

	tick_ms(LM73_READ_PERIOD_VALUE / 10 + 3);
	expect_temp(25000);
	TEST_ASSERT_EQUAL_INT32(25000, lm73_st.temp_C_i32);
}

/* SIG_LM73_READ does not wait for the read period. */
TEST(lm73, triggered_read)
{
	static const cevent_tst read_st = {.sig = SIG_LM73_READ};

	lm73_st.config_st.period_ms_u16 = 10000;
	connect_sensor(LM73_ID_REG_VALUE & 0xff);
	tick_ms(START_TICKS);
	expect_status(SIG_LM73_ONLINE);
	expect_temp(-25000);

	tick_ms(20);
	TEST_ASSERT_NULL(next_event());

	CRF_POST(&read_st, &lm73_st);
	tick_ms(4);
	expect_temp(25000);
}

/* A wrong ID: no event, the bus is reset, and after the two timeouts the driver asks again. */
TEST(lm73, read_id_retry)
{
	connect_sensor((LM73_ID_REG_VALUE & 0xff) ^ 1);
	tick_ms((LM73_RETRY_TIMEOUT + LM73_UNPLUGGED_TIMEOUT) / 10 - 10);
	TEST_ASSERT_NULL(next_event());
	TEST_ASSERT_EQUAL(1, dev_st.rx_idx_u16);
	TEST_ASSERT_EQUAL(1, bus_reset_cnt_u16);

	connect_sensor(LM73_ID_REG_VALUE & 0xff);
	tick_ms(20 + START_TICKS);
	expect_status(SIG_LM73_ONLINE);
	expect_temp(-25000);
}

/* The sensor is pulled out: offline after too many errors, and online again when it is back. */
TEST(lm73, offline_and_back)
{
	connect_sensor(LM73_ID_REG_VALUE & 0xff);
	tick_ms(START_TICKS);
	expect_status(SIG_LM73_ONLINE);
	expect_temp(-25000);

	drv_mock_st.slave_count_u16 = 0;
	tick_ms((LM73_READ_PERIOD_VALUE / 10 + 1) * (LM73_MAX_ERROR_COUNT_VALUE - 2));
	TEST_ASSERT_NULL(next_event());
	TEST_ASSERT_TRUE(lm73_st.valid_b);

	tick_ms((LM73_READ_PERIOD_VALUE / 10 + 1) * 4);
	expect_status(SIG_LM73_OFFLINE);
	TEST_ASSERT_NULL(next_event());
	TEST_ASSERT_FALSE(lm73_st.valid_b);

	connect_sensor(LM73_ID_REG_VALUE & 0xff);
	drv_mock_st.slave_count_u16 = 1;
	tick_ms(LM73_UNPLUGGED_TIMEOUT / 10 + START_TICKS);
	expect_status(SIG_LM73_ONLINE);
	expect_temp(-25000);
}

TEST_GROUP_RUNNER(lm73)
{
	RUN_TEST_CASE(lm73, no_sensor);
	RUN_TEST_CASE(lm73, start);
	RUN_TEST_CASE(lm73, read_temp_twice);
	RUN_TEST_CASE(lm73, triggered_read);
	RUN_TEST_CASE(lm73, read_id_retry);
	RUN_TEST_CASE(lm73, offline_and_back);
}
