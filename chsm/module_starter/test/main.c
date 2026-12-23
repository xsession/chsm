/* The machine from outside: events go in, its variables are looked at. The same calls belong into your program. */
#include <stdio.h>
#include "{{cookiecutter.module_name}}.h"
{% set n = cookiecutter.module_name %}{% set N = n | upper %}

#define CHECK(what) do { if (!(what)) { printf("line %d: %s\n", __LINE__, #what); failed = 1; } } while (0)
{% if cookiecutter.kind == 'crf' %}

crf_tst crf;
static {{n}}_tst machine;
static chsm_tst *machines_apst[] = {&machine.super, NULL};

static void put(signal_t signal)                         /* an event from the queue, as the main loop does it */
{
    cevent_tst event_st = {.sig = signal};

    CRF_POST(&event_st, &machine);
    while (CRF_STEP())
    {
    }
}
{% else %}

static {{n}}_t machine;

static void put({{n}}_signal_t signal)
{
    {{n}}_dispatch(&machine, signal);
}
{% endif %}
{% set s = '' if cookiecutter.kind == 'crf' else N ~ '_' %}

int main(void)
{
    int failed = 0;

{% if cookiecutter.kind == 'crf' %}
    {{n}}_ctor(&machine);
    crf_init(&crf, machines_apst, NULL, 0);
    chsm_init(&machine.super);
{% else %}
    {{n}}_init(&machine);
{% endif %}
    CHECK(!machine.lit);
    put({{s}}SWITCH);
    CHECK(machine.lit);
    put({{s}}TICK);
    put({{s}}TICK);
    CHECK(machine.lit && machine.ticks == 2);
    put({{s}}TICK);                                          /* the third: it is over */
    CHECK(!machine.lit);
    puts(failed ? "FAILED" : "OK");
    return failed;
}
