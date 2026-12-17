# Known limitations
- Only preconditioned batch reuse is demonstrated; unrestricted interactive re-encoding with all 50 blocks retained was not demonstrated.
- No same-process 5 s → 8 s reuse test, matched 8 s INT8 Cache baseline or full same-request/identical-backend numerical regression.
- The original images/prompts are private. Public or synthetic inputs have not been benchmarked.
- Object identity does not prove continuous physical residency. The swap guard samples a system counter and can be exceeded between observations.
- This uses a process-global experimental bank with early exits and environment switches. Do not treat it as thread-safe, production-ready, or verified on other models/devices. Some probe switches affect normal CLI settings; unset them or use the unmodified app for production.

- Public records are sanitized excerpts, not the complete raw traces or all individual 600-object comparison rows. The original pre-denoise timing pairs are reported measurements, but their complete event stream is not included. Early successful app telemetry lacks VM detail. See [evidence index](EVIDENCE_INDEX.md).
- Different models, inputs and phase boundaries are not interchangeable A/B controls. No new runtime or build validation was performed for this documentation-only supplement.
