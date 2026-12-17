# CANopen (CiA 301) on CHSM

A CANopen node made of state machines. Every service is a machine of its own, drawn in `doc/*.html` and generated into
`src/` and `inc/` by the CHSM tool. The node machine (`co_node_top`) runs the NMT states and passes each frame, the
1 ms tick and its own internal signals to the services it has. The application sees what happens through the node's
`send` function, as events.

| Service | Drawing | Add with | Objects |
|---|---|---|---|
| NMT slave, boot-up, node guarding | `canopen.html`, `guarding.html` | always there | 0x100C, 0x100D |
| SDO server (expedited, segmented, block with CRC) | `sdo.html` | always there; more with `sdo_server_add` | 0x1200.. |
| SDO client (the same three kinds) | `sdo_client.html` | `co_sdo_client_add` | 0x1280.. |
| Heartbeat producer and consumer | `heartbeat.html` | `co_heartbeat_add` | 0x1016, 0x1017 |
| Emergency producer and consumer, error history | `emcy.html` | `co_emcy_add` | 0x1001, 0x1003, 0x1014, 0x1015 |
| SYNC producer and consumer, with counter and window | `sync.html` | `co_sync_add` | 0x1005, 0x1006, 0x1007, 0x1019 |
| Transmit and receive PDOs, mapping, inhibit, event timer, deadline | `tpdo.html`, `rpdo.html` | `co_tpdo_add`, `co_rpdo_add` | 0x1400.., 0x1600.., 0x1800.., 0x1A00.. |
| TIME producer and consumer | `time.html` | `co_time_add` | 0x1012 |
| Store and restore parameters | (part of the node) | `config_st.storage_pst` | 0x1010, 0x1011 |
| LSS slave (CiA 305): switch, select, scan, node id, bit rate, store | `lss_slave.html` | `co_lss_slave_add` | |
| LSS master | `lss_master.html` | `co_lss_master_add` | |
| Master (CiA 302 boot of a managed node) | `remote.html` | `co_remote_add` | 0x1F80-like settings in `co_remote_cfg_tst` |

## A node in a few lines

The dictionary and the services usually come from an EDS file (see below). By hand:

```c
static co_node_tst      node_st;
static co_heartbeat_tst watch_st;
static const cevent_tst* queue_apst[8];

chsm_ctor(&node_st.super, co_node_top, queue_apst, 4, 4);
node_st.super.send = my_send;            // SIG_CAN_FRAME: put it on the bus; anything else: news for the application
node_st.config_st = (co_node_cfg_tst){.node_id_u8 = 5, .sdo_timeout_ms_u32 = 1000, .od_pst = &my_od_st};
co_heartbeat_add(&node_st, &watch_st, CO_HEARTBEAT_OF(1, 1500));
chsm_init(&node_st.super);
```

Then give `chsm_dispatch` every received frame (`SIG_CAN_FRAME`, a `can_frame_tst`) and one `SIG_SYS_TICK_1ms` every
millisecond. `co_nmt_send`, `co_sdo_read`/`co_sdo_write`, `co_tpdo_request`, `co_error_set`/`co_error_clear` and the
LSS master calls are what an application does. A node with `start_by_itself_b` set becomes operational right after
its boot-up, as a master or a node without one should.

The events the application gets are listed in `inc/canopen.h` (`SIG_CANOPEN_*`), each with its own structure.

## From an EDS file

```sh
python tools/co_od.py device.eds --name pump --out src
```

writes `pump_od.c` and `pump_od.h`: a structure with a variable for every object of the application (`pump_od_st`),
the services the EDS asks for with their defaults, and `pump_node_setup(node id)`. Comments in the EDS that other
tools ignore add what an EDS cannot say: `;Hook=function`, `;Store=1`, `;Persistent=1`, `;Size=32`. `LowLimit` and
`HighLimit` are checked on every write (`od_limits_hook`). `test/pump.eds` uses all of it.

## Settings

| Macro | Default | Meaning |
|---|---|---|
| `CO_PDO_MAX_OBJECTS` | 8 | objects in one PDO |
| `CO_ERROR_MAX` | 8 | errors active at the same time |
| `CO_ERROR_HISTORY` | 8 | entries of 0x1003 |
| `SDO_BLOCK_SIZE` | 7 | segments in one block (CiA 301 allows up to 127) |
| `SDO_BLOCK_PAUSE_MS` | 20 | after this long without a segment, the receiver of a block confirms what came in order, so a lost last segment is sent again instead of waiting for the timeout |

## Limits

* 11-bit identifiers only (CAN 2.0A); frames with 29-bit identifiers are not CANopen and are left to the application.
* PDO mapping is in whole bytes; at most `CO_PDO_MAX_OBJECTS` objects of up to 8 bytes.
* SYNC periods and all timers are counted in 1 ms ticks.
* A domain read by block upload is fetched again from its hook for a block that is repeated.
* Stored COB-IDs are absolute: a node that changes its node id keeps the stored identifiers.

## Changing a machine

Edit the drawing in `doc/` with the CHSM editor (or its HTML directly) and run `python -m chsm run doc/<name>.html`
from `languages/` with `PYTHONPATH` pointing at it. The jobs are in `modules/.chsm/settings.json`. The action and guard
functions are in `src/*_functions.c`, written by hand.

## Tests

* `test/`: Unity tests of every service (`canopen_crf_test`, built by the C project's CMake). `test/tsrc/co_services_test.c`
  puts the pump of `pump.eds` and a master on one bus in memory and checks NMT, heartbeat, guarding, SDO of every
  kind and length (also with lost frames), PDOs, SYNC, EMCY, TIME, storage, LSS and the master's boot of a node.
* The stack was also checked against CANopenNode v1 on one bus in memory, in both directions (SDO of every kind, PDOs,
  heartbeat, emergency and SYNC). CANopenNode is not part of this repository.
* embeddyn runs the same module as firmware on two emulated STM32L476 (bxCAN, a Renode CAN hub):
  `examples/mechatronics/firmware/canopen-chsm-l476` and `tests/mechatronics/test_canopen_chsm_l476.py` there.
