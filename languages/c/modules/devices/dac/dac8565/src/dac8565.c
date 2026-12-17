#include "chsm.h"
#include "cevent.h"
#include "dac8565_functions.h"
#include "dac8565.h"


static chsm_result_ten s_idle(chsm_tst *self, const cevent_tst *e_pst);
static chsm_result_ten s_sending(chsm_tst *self, const cevent_tst *e_pst);

static chsm_result_ten s_idle(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_DAC8565_OUTPUTS:
            dac8565_take(self, e_pst);
            break;
    }

    if (dac8565_waiting(self, e_pst))
    {
        dac8565_send_next(self, e_pst);
        return chsm_transition(self, s_sending);
    }

    return chsm_ignored(self);
}

static chsm_result_ten s_sending(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case SIG_DAC8565_OUTPUTS:
            dac8565_take(self, e_pst);
            break;

        case SIG_SPI_MASTER_RESULT_FAIL:
            dac8565_failed(self, e_pst);
            return chsm_transition(self, s_idle);

        case SIG_SPI_MASTER_RESULT_SUCCESS:
            if (dac8565_more(self, e_pst))
            {
                dac8565_send_next(self, e_pst);
                break;
            }
            if (dac8565_waiting(self, e_pst))
            {
                dac8565_done(self, e_pst);
                dac8565_send_next(self, e_pst);
                break;
            }
            dac8565_done(self, e_pst);
            return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}


chsm_result_ten dac8565_top(chsm_tst *self, const cevent_tst *e_pst)
{
    switch(e_pst->sig)
    {
        case C_SIG_INIT:
            dac8565_init(self, e_pst);
            return chsm_transition(self, s_idle);
    }

    return chsm_ignored(self);
}
