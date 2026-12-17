# Evidence index and audit trail

Original implementation: [b669efb](https://github.com/capskov/H3cApp/commit/b669efbfd06fcde9a97e4bd914853e0b378bf9db). This supplement uses existing local review bundles and previously published JSON excerpts. It adds numeric selections and documented provenance, not new measurements. Original private images, prompts, latents, absolute paths and raw logs are not redistributed.

| Evidence | What it establishes |
|---|---|
| [Early Resident samples](evidence/early_resident_samples.csv) | Selected numeric app-side trace rows from original success, A1, W2 and L1; first-sample-relative I/O and Swapouts, original elapsed time, RAM, RSS and available VM counters |
| [R9A](evidence/R9A.json), [R10B](evidence/R10B.json), [R10C](evidence/R10C.json) | Final allocation failure; paced loading reaches pre-enqueue; extended probe still fails |
| [R11A](evidence/R11A.json), [R11B](evidence/R11B.json), [conversion checks](evidence/conversion_checks.md) | Direct conversion sample parity and probe behavior |
| [R12A](evidence/R12A.json), [R14A](evidence/R14A.json), [R14B](evidence/R14B.json) | GPU group/phase experiments, full 8 s success and failed repeat |
| [R13P](evidence/R13P.json) | Direct-preload probe still fails |
| [cache_5s](evidence/cache_5s.json), [resident10_5s](evidence/resident10_5s.json), [resident20_5s](evidence/resident20_5s.json) | Three completed GXS timing/swap observations, not a statistical benchmark |
| [Olivia empty bank](evidence/Olivia_empty_bank.json), [guided bank](evidence/Olivia_guide_bank.json) | Blind preload failure and live-bank conditioning failure |
| [V4A R1](evidence/V4A_R1_5s.json), [R2](evidence/V4A_R2_5s.json), [8 s](evidence/V4A_8s.json) | Batch timings, buffer-identity aggregates, 50/0 load counts, conditioning hashes, decoded video acceptance |
| [Original technical report, Chinese](REPORT.zh-CN.md) | Measured 21.86/0.22, 22.07/0.22 and 21.76/0.21 s prep pairs; 8 s final-layer time 21.40 s and single-output stage calculations |
| [Research history](RESEARCH_HISTORY.md) | Experiment rationale, ordering and interpretation |

## Field definitions

CSV: elapsed seconds from job start; read and swap deltas in bytes relative to first sampled row for each run; ram_B is the original sampled system RAM metric; rss_KiB is sampled process RSS; detailed VM values are page counts (16,384 bytes/page for these recorded runs). Blank values mean not collected or no phase label, not zero. Selected rows include the early phase and terminal sample, not a complete trace. Labels are anonymous; no source paths included.

JSON: the original diagnostic excerpts use elapsed/wall_seconds for experiment duration and final_swap_bytes/swap/swap_total_bytes for incremental system Swapouts (bytes). whole_disk_delta is whole-machine read/write bytes; last_events contains selected ending events, not the full trace. status/exit alone does not imply output success: consult the recorded phase and decode/full_acceptance. V4A timings give per-request stages; decode records give complete-frame checks; hashes and borrow_same_backing_objects are the instrumented comparisons.

Use MiB = bytes / 1,048,576 and GiB = bytes / 1,073,741,824. Prep reduction = (initial − reused)/initial; rounded inputs give approximate percentages. The 128 MiB guard is a stop trigger, not a hard cap on final swap.

## What is still unavailable publicly

The full original logs for all initial probes, exact start/end event pairs for each reported pre-denoise timing, and the complete 600-row capture/borrow object maps are not present in this release. The documented prep timings and aggregate comparisons are retained as measured results from the local technical report, not independently regenerated. The public inputs have not been run, and numerical parity against an unmodified engine remains untested. No synthetic replacement evidence has been created.
