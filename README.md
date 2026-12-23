# C.yml

Lightweight C11 YAML linter and CLI for Termux / `aarch64`.

## Benchmark (Termux / aarch64, `clang -O3`, commit `f37b1f1`)

| Workload | `C.yml` (`-O3`) | `C.yml` (`ASan+UBSan`) | `PY-SCAN` (line scan) | `PyYAML 6.0.5` (`safe_load`) |
| :--- | ---: | ---: | ---: | ---: |
| 25k keys (valid, dup check on) | 13.17 ms (4.1 MB) | 34.10 ms (8.6 MB) | 42.91 ms (16.8 MB) | 4565.38 ms (56.3 MB) |
| 25k keys + tail duplicate | 12.41 ms (4.5 MB) | 33.38 ms (11.4 MB) | 42.56 ms (17.3 MB) | — |
| 4 MB quoted line | 7.05 ms (6.7 MB) | 18.72 ms (15.6 MB) | 589.82 ms (21.0 MB) | 5168.64 ms (56.3 MB) |
| 512 x 4 KB keys | 3.70 ms (6.7 MB) | 6.42 ms (18.7 MB) | 8.42 ms (24.4 MB) | — |
