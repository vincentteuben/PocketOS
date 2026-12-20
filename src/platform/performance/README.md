# performance target

This target executes the benchmark manifest shared with the on-device `PERF`
application. It has no SDL or testing-framework dependency.

Run it from the repository root:

```sh
sh build.sh performance
```

The build uses `-O2`, executes all 31 memory, Core and graphics cases, prints a
categorized calls-per-second report and stores the same output at:

```text
src/platform/performance/build/performance.txt
```

The report measures API calls rather than pixels. Absolute values depend on
the host or embedded target, compiler and optimization settings. Allocator
setup/cleanup is kept outside the named allocation/free timing intervals.

The normal root command runs this target after GTest/coverage and before SDL:

```sh
sh build.sh
```
