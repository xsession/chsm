= Configuration

== CMake Build System

The C runtime uses CMake 3.19 or newer with functions from the submodule `cmake_utils`.

=== Functions

- *`add_module_lib`* — Create a static library from module sources with correct includes and link deps.
- *`add_module_test`* — Create a Unity test executable linked to the module under test.

=== Build Commands

```bash
git submodule update --init languages/c/cmake_utils languages/c/unity
cmake -B build -S languages/c -DCHSM_BUILD_TESTS=ON
cmake --build build
ctest --test-dir build --output-on-failure
```

=== Cross-Compilation

```bash
cmake -B build-stm32 -S languages/c \
    -DCMAKE_TOOLCHAIN_FILE=cmake_utils/compilers/toolchain-stm32l4.cmake
```

== Runtime Tuning

=== Profiles

#table(
  columns: (1fr, 2fr, 2fr),
  table.header([*Profile*], [*Flags*], [*Use Case*]),
  [Development], [_(none)_], [Full diagnostics, debug logging, fault counters.],
  [Release], [`CHSM_CFG_LITE`], [Reduced RAM; overflow diagnostics retained.],
  [Minimal], [`LITE + NO_FAULT_CNT + NO_DEBUG`], [Smallest footprint (≤ 8 KB RAM MCUs).],
)

=== RAM (Cortex-M, 32-bit)

#table(
  columns: (2fr, 1fr, 1fr, 1fr, 1fr),
  table.header([*Config*], [*`cqueue_tst`*], [*`chsm_tst`*], [*`cpool_tst`*], [*`crf_tst`*]),
  [Default], [32 B], [76 B], [20 B], [32 B],
  [`CHSM_CFG_LITE`], [16 B], [44 B], [12 B], [12 B],
  [`+ NO_FAULT_CNT`], [12 B], [36 B], [12 B], [12 B],
)

`chsm_tst` contains its two queues. `CHSM_CFG_NO_DEBUG` saves 20 bytes for each module that has a `debug_prefix`.

=== Queue Sizing

- *Event queue*: 8–16 entries (power of 2). Covers ISR burst between `crf_step` calls.
- *Defer queue*: 4 entries. Rarely more than 2–3 deferred simultaneously.

=== Pool Sizing

+ Identify the largest derived event type.
+ Count peak in-flight events (queued + deferred + dispatching).
+ Add 2–4 blocks margin.

== Project Settings

`.chsm/settings.json`, in the folder of a file or above it, lists the jobs that make code for it. Each key is the name of a file; paths are relative to that file.

#table(
  columns: (1fr, 3fr),
  table.header([*Key of a job*], [*Meaning*]),
  [`output`], [the file to write],
  [`target`], [instead of `template`: a built-in target; `output` is then a folder, and `headers` one for the headers],
  [`template`], [one of `chsm/templates`, or a file in the `.chsm` folder],
  [`template_params`], [whatever the template uses, as `data.template_params`],
  [`insert`], [`start_mark` and `end_mark`: write only between these lines of an existing file],
  [`once`], [write only if the file is not there yet],
  [`language`], [gives the template `data.machine`, written for one of the languages],
  [`raw_data`], [gives the template the drawing itself, as `data.raw_data`],
  [`dump_ir`], [also write a `.json` with all that the template gets beside the drawing],
)
