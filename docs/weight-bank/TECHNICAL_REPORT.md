# Fixed DiT weights across requests
The original Prepared DiT cache is keyed by request conditioning. Reusing that whole object after dropping the conditioning key would risk using another request's state. Instead, this experiment keeps the normal key and separates fixed weight ownership from request state. Separate contexts precompute the two requests' text, image, refined text and schedule data. The first denoise loads and captures 50 blocks once. Subsequent denoise borrows the same backing buffers while consuming its own prepared conditioning. After both latents are produced, the bank is released before VAE decoding.

Evidence: per-layer/field Metal buffer identity and byte size were compared across both denoises (600 entries); normal block loader counters were 50 and 0. Per-job conditioning round-trip hashes were checked. Object identity is not a measurement of physical residency. No full same-request numerical regression against ordinary Resident was completed.

Earlier probes support transient memory pressure as an explanation: startup can fail during allocation or first denoise submission, and late conditioning while the bank is live can also trigger swap. These are observed phase correlations, not proof of a specific macOS paging rule. See [research history](RESEARCH_HISTORY.md) and [sanitized measurements](evidence/).

## Mechanism and interpretation

The key engineering change is resource lifetime scheduling, not a modification of the neural network: conditioning A/B → one fixed-weight load → sequential denoise A/B → release bank → serial decoding. The previous Prepared DiT cache mixes task-specific state with prepared resources; a weight-only bank must not bypass its conditioning key. The early failure probes suggest transient allocation pressure around load and enqueue, but cannot identify the specific compressed pages or prove the cause. The failed live-bank conditioning experiment occurs before borrow, so does not refute weight independence.

The successful bank records 19,280,870,400 logical bytes across 600 backing objects and 50/0 loader calls. Early GXS conversion checks are limited samples, not full regression. CPU pacing and GPU grouping are separate experiments; the final tested settings are 300 ms every two CPU-loaded layers and ten GPU blocks per submission group.

For a detailed chronology and data provenance, see [research history](RESEARCH_HISTORY.md), [evidence index](EVIDENCE_INDEX.md), [benchmarks](BENCHMARKS.md) and [technical references](REFERENCES.md). The original implementation remains at [b669efb](https://github.com/capskov/H3cApp/commit/b669efbfd06fcde9a97e4bd914853e0b378bf9db).
