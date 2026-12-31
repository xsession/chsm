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
#include "{{cookiecutter.module_name}}.h"
#include "{{cookiecutter.module_name}}_regs.h"
#include "cevent.h"
#include "sys_if.h"

TEST_GROUP({{cookiecutter.module_name}});

ut_i2c_driver_mock_tst  drv_mock_st;
i2c_driver_if_tst*      drv_pst = (i2c_driver_if_tst *)&drv_mock_st;

const cevent_tst*		i2c_master_events_apst[8];
i2c_master_tst			i2c_master_st;

const cevent_tst*		{{cookiecutter.module_name}}_events_apst[8];
{{cookiecutter.module_name}}_tst				{{cookiecutter.module_name}}_st;


{{cookiecutter.module_name}}_tst *self = 		&{{cookiecutter.module_name}}_st; // CRF_SEND_FUNC and the macros of the module use this name

chsm_tst*				hsm_apst[] = {
	(chsm_tst*)(&i2c_master_st),
	(chsm_tst*)(&{{cookiecutter.module_name}}_st),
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

		CRF_POST(&tick_10ms_st, &{{cookiecutter.module_name}}_st);

		while(CRF_STEP())
		{
		}
	}
}

void {{cookiecutter.module_name}}_send(chsm_tst *self, const cevent_tst *e_pst)
{
	switch(e_pst->sig)
	{
		case SIG_{{cookiecutter.module_name|upper}}_TEMP:
		case SIG_{{cookiecutter.module_name|upper}}_ONLINE:
		case SIG_{{cookiecutter.module_name|upper}}_OFFLINE:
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

TEST_SETUP({{cookiecutter.module_name}})
{
    memset(events_apst, 0, sizeof(events_apst));
    memset(&q_st, 0, sizeof(q_st));
    memset(&drv_mock_st, 0, sizeof(drv_mock_st));
    memset(&i2c_master_st, 0, sizeof(i2c_master_st));
    memset(&crf, 0, sizeof(crf));
    memset(&i2c_master_events_apst, 0, sizeof(i2c_master_events_apst));
    memset(&pool_buff_au8, 0, sizeof(pool_buff_au8));
    memset(&pool_ast, 0, sizeof(pool_ast));
    memset(&{{cookiecutter.module_name}}_st, 0, sizeof({{cookiecutter.module_name}}_st));

	cpool_init(pool_ast+0, pool_buff_au8, 24, 16);

    cqueue_init(&q_st, events_apst, 4);

    ut_i2c_driver_mock_init(&drv_mock_st);
	drv_mock_st.intf_st.reset_slave_comm = count_bus_reset;
	bus_reset_cnt_u16 = 0;

	i2c_master_st.config_st.driver_pst = drv_pst;
	chsm_ctor(&i2c_master_st.super, i2c_master_top, i2c_master_events_apst, 4, 4);
	chsm_ctor(&{{cookiecutter.module_name}}_st.super, {{cookiecutter.module_name}}_top, {{cookiecutter.module_name}}_events_apst, 8, 0);
	
	{{cookiecutter.module_name}}_st.config_st = ({{cookiecutter.module_name}}_cfg_tst){
		.address_u8 = 			{{cookiecutter.module_name|upper}}_I2C_ADDRESS,
		.id_u16 = 				0xabcd,
		.period_ms_u16 = 		{{cookiecutter.module_name|upper}}_READ_PERIOD_VALUE,
		.max_error_cnt_u16 = 	{{cookiecutter.module_name|upper}}_MAX_ERROR_COUNT_VALUE
		};

	CRF_SEND_FUNC(&{{cookiecutter.module_name}}_st) = {{cookiecutter.module_name}}_send;

	crf_init(&crf, hsm_apst, pool_ast, 1);
	chsm_init((chsm_tst *)&i2c_master_st);
	chsm_init((chsm_tst *)&{{cookiecutter.module_name}}_st);
}

TEST_TEAR_DOWN({{cookiecutter.module_name}})
{
}

/* The next event the driver sent to the application, NULL if there is none. */
static const cevent_tst* next_event(void)
{
	return q_st.get(&q_st);
}

static void expect_status(signal_t sig)
{
	const {{cookiecutter.module_name}}_status_tst* s_pst = (const {{cookiecutter.module_name}}_status_tst*)next_event();

	TEST_ASSERT_NOT_NULL(s_pst);
	TEST_ASSERT_EQUAL(sig, s_pst->super.sig);
	TEST_ASSERT_EQUAL_HEX16(0xabcd, s_pst->id_u16);
	CRF_GC(s_pst);
}

static void expect_temp(int32_t temp_C_i32)
{
	const {{cookiecutter.module_name}}_temp_tst* t_pst = (const {{cookiecutter.module_name}}_temp_tst*)next_event();

	TEST_ASSERT_NOT_NULL(t_pst);
	TEST_ASSERT_EQUAL(SIG_{{cookiecutter.module_name|upper}}_TEMP, t_pst->super.sig);
	TEST_ASSERT_EQUAL_INT32(temp_C_i32, t_pst->temp_C_i32);
	TEST_ASSERT_EQUAL_HEX16(0xabcd, t_pst->id_u16);
	CRF_GC(t_pst);
}

/* What the sensor answers, in the order it is read. */
static i2c_mock_slave_device_tst dev_st;

static void connect_sensor(uint8_t id_low_u8)
{
	dev_st = (i2c_mock_slave_device_tst){
		.address_u8 = {{cookiecutter.module_name|upper}}_I2C_ADDRESS,
		.nack_idx_u16 = 255,
		.tx_data_au8 = { {{cookiecutter.module_name|upper}}_ID_REG_VALUE >> 8, id_low_u8,
						0xf3, 0x80,		// -25 °C
						0x0c, 0x80}		// +25 °C
	};

	drv_mock_st.slave_pst = &dev_st;
}

/* Until the first temperature was read, but not yet the second one. */
#define START_TICKS		40

/* Nothing is on the bus: no event. */
TEST({{cookiecutter.module_name}}, no_sensor)
{
	drv_mock_st.slave_count_u16 = 0;

	tick_ms(100);

	TEST_ASSERT_NULL(next_event());
	TEST_ASSERT_FALSE({{cookiecutter.module_name}}_st.valid_b);
}

/* The ID is right: the driver sets the sensor up, goes online and reads. */
TEST({{cookiecutter.module_name}}, start)
{
	const uint8_t expected_au8[] = {
		{{cookiecutter.module_name|upper}}_REG_ID,
		{{cookiecutter.module_name|upper}}_REG_CONFIG, {{cookiecutter.module_name|upper}}_POWER_OFF,
		{{cookiecutter.module_name|upper}}_REG_CTRLSTATUS, {{cookiecutter.module_name|upper}}_RESOLUTION_14BIT,
		{{cookiecutter.module_name|upper}}_REG_CONFIG, {{cookiecutter.module_name|upper}}_POWER_ON,
		{{cookiecutter.module_name|upper}}_REG_TEMPERATURE};

	connect_sensor({{cookiecutter.module_name|upper}}_ID_REG_VALUE & 0xff);
	tick_ms(START_TICKS);

	expect_status(SIG_{{cookiecutter.module_name|upper}}_ONLINE);
	expect_temp(-25000);
	TEST_ASSERT_NULL(next_event());
	TEST_ASSERT_TRUE({{cookiecutter.module_name}}_st.valid_b);

	TEST_ASSERT_EQUAL(sizeof(expected_au8), dev_st.rx_idx_u16);
	TEST_ASSERT_EQUAL_HEX8_ARRAY(expected_au8, dev_st.rx_data_au8, sizeof(expected_au8));
}

/* The temperature comes again after the read period. */
TEST({{cookiecutter.module_name}}, read_temp_twice)
{
	connect_sensor({{cookiecutter.module_name|upper}}_ID_REG_VALUE & 0xff);
	tick_ms(START_TICKS);
	expect_status(SIG_{{cookiecutter.module_name|upper}}_ONLINE);
	expect_temp(-25000);

	tick_ms({{cookiecutter.module_name|upper}}_READ_PERIOD_VALUE / 10 + 3);
	expect_temp(25000);
	TEST_ASSERT_EQUAL_INT32(25000, {{cookiecutter.module_name}}_st.temp_C_i32);
}

/* SIG_{{cookiecutter.module_name|upper}}_READ does not wait for the read period. */
TEST({{cookiecutter.module_name}}, triggered_read)
{
	static const cevent_tst read_st = {.sig = SIG_{{cookiecutter.module_name|upper}}_READ};

	{{cookiecutter.module_name}}_st.config_st.period_ms_u16 = 10000;
	connect_sensor({{cookiecutter.module_name|upper}}_ID_REG_VALUE & 0xff);
	tick_ms(START_TICKS);
	expect_status(SIG_{{cookiecutter.module_name|upper}}_ONLINE);
	expect_temp(-25000);

	tick_ms(20);
	TEST_ASSERT_NULL(next_event());

	CRF_POST(&read_st, &{{cookiecutter.module_name}}_st);
	tick_ms(4);
	expect_temp(25000);
}

/* A wrong ID: no event, the bus is reset, and after the two timeouts the driver asks again. */
TEST({{cookiecutter.module_name}}, read_id_retry)
{
	connect_sensor(({{cookiecutter.module_name|upper}}_ID_REG_VALUE & 0xff) ^ 1);
	tick_ms(({{cookiecutter.module_name|upper}}_RETRY_TIMEOUT + {{cookiecutter.module_name|upper}}_UNPLUGGED_TIMEOUT) / 10 - 10);
	TEST_ASSERT_NULL(next_event());
	TEST_ASSERT_EQUAL(1, dev_st.rx_idx_u16);
	TEST_ASSERT_EQUAL(1, bus_reset_cnt_u16);

	connect_sensor({{cookiecutter.module_name|upper}}_ID_REG_VALUE & 0xff);
	tick_ms(20 + START_TICKS);
	expect_status(SIG_{{cookiecutter.module_name|upper}}_ONLINE);
	expect_temp(-25000);
}

/* The sensor is pulled out: offline after too many errors, and online again when it is back. */
TEST({{cookiecutter.module_name}}, offline_and_back)
{
	connect_sensor({{cookiecutter.module_name|upper}}_ID_REG_VALUE & 0xff);
	tick_ms(START_TICKS);
	expect_status(SIG_{{cookiecutter.module_name|upper}}_ONLINE);
	expect_temp(-25000);

	drv_mock_st.slave_count_u16 = 0;
	tick_ms(({{cookiecutter.module_name|upper}}_READ_PERIOD_VALUE / 10 + 1) * ({{cookiecutter.module_name|upper}}_MAX_ERROR_COUNT_VALUE - 2));
	TEST_ASSERT_NULL(next_event());
	TEST_ASSERT_TRUE({{cookiecutter.module_name}}_st.valid_b);

	tick_ms(({{cookiecutter.module_name|upper}}_READ_PERIOD_VALUE / 10 + 1) * 4);
	expect_status(SIG_{{cookiecutter.module_name|upper}}_OFFLINE);
	TEST_ASSERT_NULL(next_event());
	TEST_ASSERT_FALSE({{cookiecutter.module_name}}_st.valid_b);

	connect_sensor({{cookiecutter.module_name|upper}}_ID_REG_VALUE & 0xff);
	drv_mock_st.slave_count_u16 = 1;
	tick_ms({{cookiecutter.module_name|upper}}_UNPLUGGED_TIMEOUT / 10 + START_TICKS);
	expect_status(SIG_{{cookiecutter.module_name|upper}}_ONLINE);
	expect_temp(-25000);
}

TEST_GROUP_RUNNER({{cookiecutter.module_name}})
{
	RUN_TEST_CASE({{cookiecutter.module_name}}, no_sensor);
	RUN_TEST_CASE({{cookiecutter.module_name}}, start);
	RUN_TEST_CASE({{cookiecutter.module_name}}, read_temp_twice);
	RUN_TEST_CASE({{cookiecutter.module_name}}, triggered_read);
	RUN_TEST_CASE({{cookiecutter.module_name}}, read_id_retry);
	RUN_TEST_CASE({{cookiecutter.module_name}}, offline_and_back);
}
