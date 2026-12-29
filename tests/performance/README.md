# Performance benchmarks

The performance suite is intentionally separate from the correctness
regressions because its runtime and throughput depend on the host.

Run the performance benchmarks with:

```bash
make performance
```

The Kelvin–Helmholtz benchmark builds a `128^3` periodic problem with `32^3`
blocks and evolves it for one unit-domain sound-crossing time. It requires a
measured solver runtime of at least 30 seconds. The linear-wave benchmark uses
the standard one-dimensional `128`-zone, `x1`-propagating case for two sound
crossings; it is intentionally a short baseline rather than a one-minute
workload.

Both benchmarks report elapsed seconds, zone-cycles per second, and
zone-cycles per second per MPI rank. Both currently run with one MPI rank, so
that per-rank value is used as the one-computing-unit proxy and must be
strictly greater than `1.0e6 zone-cycles/s/rank`.

The dedicated performance job archives the three-dimensional workload. The
one-dimensional workload also runs in every compiler/OS entry of the CI
regression matrix, so its history can be compared across compilers and
architectures. Matrix records include the compiler version, runner
architecture, and CPU information (`lscpu` on Linux or a platform CPU query
on macOS). Those jobs also archive a `regression_suite` record containing the
active rank-minute total for the correctness regressions.

On pushes to `main` and `dev`, CI appends the structured results to the durable
`performance-history` branch, in `history/main.jsonl` or `history/dev.jsonl`.
Pull-request runs still execute the benchmarks but do not archive results. If the selected
history contains regression or one-dimensional results but no three-dimensional
benchmark yet, the published table shows the latest passing commit without 3D rankings.

The published table can be scoped without changing code. Set the GitHub
repository variables `PERFORMANCE_EARLIEST_COMMIT` to an inclusive full or
abbreviated SHA and `PERFORMANCE_COMMIT_BLACKLIST` to a space- or
comma-separated list of SHAs to exclude. The same filters are available
locally with `make performance-docs PERFORMANCE_EARLIEST_COMMIT=<sha>` and
`PERFORMANCE_COMMIT_BLACKLIST="<sha1> <sha2>"`.

The sound speed is the initial ambient-density (`rho = 1`) value,
`sqrt(gamma * pressure / rho)`, with `gamma = 5/3` and `pressure = 2.5`.
