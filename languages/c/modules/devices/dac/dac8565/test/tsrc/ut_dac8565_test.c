/*
 * ut_dac8565_test.c: the DAC8565 module with the SPI master on the SPI driver mock.
 */
#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "unity_fixture.h"
#include "crf.h"
#include "ut_spi_driver_mock.h"
#include "spi_master.h"
#include "dac8565.h"

TEST_GROUP(dac8565);

static ut_spi_driver_mock_tst   drv_mock_st;
static spi_mock_slave_device_tst dev_st;
static const cevent_tst*        spi_master_events_apst[8];
static spi_master_tst           spi_master_st;
static const cevent_tst*        dac8565_events_apst[8];
static dac8565_tst              dac8565_st;
static chsm_tst*                hsm_apst[] = {(chsm_tst *)(&spi_master_st), (chsm_tst *)(&dac8565_st), NULL};
static uint8_t                  pool_buff_au8[1024];
static cpool_tst                pool_ast[1];
crf_tst                         crf;
static uint32_t                 success_u32, fail_u32;

static void dac8565_send(chsm_tst *self, const cevent_tst *e_pst)
{
    (void)self;
    switch (e_pst->sig)
    {
        case SIG_SPI_MASTER_TRANSACTION:    CRF_POST(e_pst, &spi_master_st); return;
        case SIG_DAC8565_SUCCESS:           success_u32++; break;
        case SIG_DAC8565_FAIL:              fail_u32++; break;
        default:                            break;
    }
    CRF_GC(e_pst);
}

/* until nothing moves any more */
static void run(void)
{
    for (uint32_t i = 0; i < 1000; i++)
    {
        while (CRF_STEP()) {}
        drv_mock_st.tick(&drv_mock_st);
    }
}

static void outputs(uint16_t a, uint16_t b, uint16_t c, uint16_t d)
{
    dac8565_outputs_tst* t_pst = CRF_NEW(SIG_DAC8565_OUTPUTS);

    TEST_ASSERT_NOT_NULL(t_pst);
    t_pst->outputs[0] = a;
    t_pst->outputs[1] = b;
    t_pst->outputs[2] = c;
    t_pst->outputs[3] = d;
    CRF_POST(t_pst, &dac8565_st);
}

TEST_SETUP(dac8565)
{
    memset(&drv_mock_st, 0, sizeof drv_mock_st);
    memset(&dev_st, 0, sizeof dev_st);
    memset(&spi_master_st, 0, sizeof spi_master_st);
    memset(&dac8565_st, 0, sizeof dac8565_st);
    memset(&crf, 0, sizeof crf);
    memset(pool_ast, 0, sizeof pool_ast);
    success_u32 = fail_u32 = 0;

    cpool_init(pool_ast, pool_buff_au8, 24, 16);
    ut_spi_driver_mock_init(&drv_mock_st);
    drv_mock_st.slave_pst = &dev_st;
    drv_mock_st.slave_count_u16 = 1;

    spi_master_st.config_st.driver_pst = (spi_driver_if_tst *)&drv_mock_st;
    chsm_ctor(&spi_master_st.super, spi_master_top, spi_master_events_apst, 8, 4);
    chsm_ctor(&dac8565_st.super, dac8565_top, dac8565_events_apst, 8, 4);
    dac8565_st.super.send = dac8565_send;
    crf_init(&crf, hsm_apst, pool_ast, 1);
    chsm_init(&spi_master_st.super);
    chsm_init(&dac8565_st.super);
}

TEST_TEAR_DOWN(dac8565)
{
}

/* Four frames: A, B and C into their buffers, D into its buffer and then all DACs (SBAS411C table 6). */
TEST(dac8565, set_outputs)
{
    const uint8_t expected_au8[] = {0x00, 0x12, 0x34, 0x02, 0x56, 0x78, 0x04, 0x9A, 0xBC, 0x26, 0xDE, 0xF0};

    outputs(0x1234, 0x5678, 0x9ABC, 0xDEF0);
    run();
    TEST_ASSERT_EQUAL(12, dev_st.idx_u16);
    TEST_ASSERT_EQUAL_HEX8_ARRAY(expected_au8, dev_st.rx_data_au8, sizeof expected_au8);
    TEST_ASSERT_EQUAL(1, success_u32);
    TEST_ASSERT_EQUAL(0, fail_u32);
}

/* Outputs that come during a write follow it; of several only the newest. */
TEST(dac8565, newest_outputs_follow)
{
    outputs(1, 2, 3, 4);
    outputs(5, 6, 7, 8);
    outputs(9, 10, 11, 12);
    run();
    TEST_ASSERT_EQUAL(24, dev_st.idx_u16);
    TEST_ASSERT_EQUAL_HEX8(0x00, dev_st.rx_data_au8[0]);
    TEST_ASSERT_EQUAL_HEX8(1, dev_st.rx_data_au8[2]);
    TEST_ASSERT_EQUAL_HEX8(9, dev_st.rx_data_au8[14]);
    TEST_ASSERT_EQUAL_HEX8(0x26, dev_st.rx_data_au8[21]);
    TEST_ASSERT_EQUAL_HEX8(12, dev_st.rx_data_au8[23]);
    TEST_ASSERT_EQUAL(2, success_u32);
}

/* A transfer the driver refuses ends the write. */
TEST(dac8565, failure)
{
    drv_mock_st.slave_count_u16 = 0;
    outputs(1, 2, 3, 4);
    run();
    TEST_ASSERT_EQUAL(0, success_u32);
    TEST_ASSERT_EQUAL(1, fail_u32);

    drv_mock_st.slave_count_u16 = 1;
    outputs(1, 2, 3, 4);
    run();
    TEST_ASSERT_EQUAL(1, success_u32);
}

TEST_GROUP_RUNNER(dac8565)
{
    RUN_TEST_CASE(dac8565, set_outputs);
    RUN_TEST_CASE(dac8565, newest_outputs_follow);
    RUN_TEST_CASE(dac8565, failure);
}
