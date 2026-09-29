# Performance benchmarks

The performance suite is intentionally separate from the correctness
regressions because its runtime and throughput depend on the host.

Run the performance benchmarks with:

```bash
make performance
```

The Kelvin–Helmholtz benchmark builds a `128^3` periodic problem with `32^3`
blocks and evolves it for two unit-domain sound-crossing times. It requires a
measured solver runtime of at least 60 seconds. The linear-wave benchmark uses
the standard one-dimensional `128`-zone, `x1`-propagating case for two sound
crossings; it is intentionally a short baseline rather than a one-minute
workload.

Both benchmarks report elapsed seconds, zone-cycles per second, and
zone-cycles per second per MPI rank. Both currently run with one MPI rank, so
that per-rank value is used as the one-computing-unit proxy and must be
strictly greater than `1.0e6 zone-cycles/s/rank`.

On pushes to `main` and `dev`, CI appends the structured results to the durable
`performance-history` branch, in `history/main.jsonl` or `history/dev.jsonl`.
Pull-request runs still execute the benchmarks but do not archive results.

The sound speed is the initial ambient-density (`rho = 1`) value,
`sqrt(gamma * pressure / rho)`, with `gamma = 5/3` and `pressure = 2.5`.
