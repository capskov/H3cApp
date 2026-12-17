# Research history, methods and evidence

## Device and experiment scope

M5 MacBook Air, 32 GB unified memory, arm64, macOS 27.3. The application and system swap settings were not modified; experiments used a separate build based on H3cApp 0.14.2, commit `1fd091059ac53f316f377a4b1ea6650b80c9f8cd`. Early Resident experiments used GXS v5 Turbo INT8; final cross-request experiments used Olivia Hybrid INT8. Do not pool these as a matched model benchmark. The typical configuration was FL2VA, 384×672, 24 fps, Euler, 4 steps, 50 blocks, Quality, audio shift 4, reuse 1, seed 368041, no added LoRA. The 5-second setting yielded 124 frames and the 8-second setting 192 frames. The incremental system Swapouts stop trigger was 128 MiB; observed values can overshoot before cancellation.

## 1. Discovery: a full Resident run was possible but not reliable

An initial GXS 8-second Resident job completed in about 389.6 s with approximately 0.94 MiB additional Swapouts and a sampled system RAM peak near 28.32 GiB. Repeating the request, warming the cache with another job, and reducing background activity did not reliably reproduce it. Subsequent reboot/warmup attempts also failed to establish reliability.

The [early sample extract](evidence/early_resident_samples.csv) contains numeric, de-identified samples from the original app-side JSONL traces. Elapsed time is relative to each task. Disk and swap deltas use the first available sample as zero, so they do not necessarily include the first ~1.2 s. The earlier successful trace does not include detailed VM page counters or stage labels. The failed traces do.

| Run | Result | Elapsed / terminal sample | Additional Swapouts |
|---|---|---:|---:|
| Original Resident success | Completed | ~389.6 s | 0.94 MiB |
| A1, repeat | Cancelled | 87.78 s | 3079.19 MiB |
| W2, after cache warmup | Cancelled | 95.60 s | 3476.00 MiB |
| L1, lighter background | Cancelled | 20.06 s | 1335.69 MiB |

During A1 at 23.78 s and W2 at 24.58 s, compressor occupied pages reached about 14.58 and 13.14 GiB respectively (16 KiB per page). Stored/occupied page ratios were about 1.14 in both samples. Shortly afterwards, near first denoise enqueue, swap-out rose sharply; by 34.75/35.80 s wired pages represented about 17.02/17.24 GiB. L1 already showed precompute AdaLN at its first sample, then failed during core loading. This makes a text-encoder-only explanation insufficient. Low compression ratios do not identify the objects being compressed.

The successful run's whole-device read counter increased about 22.26 decimal GB between 12.86 and 39.84 s (~0.83 GB/s). W2 increased about 19.19 GB between 12.50 and 28.21 s (~1.22 GB/s). These are proxy windows, not exact engine-only weight-loading bandwidth or identical phase boundaries. They motivated a controlled loading-cadence experiment; they do not prove faster reading caused the failure. Cumulative Swapouts at startup is a historical counter, not current swap occupancy.

## 2. Controlled engineering experiments

| Experiment | Change or probe | Elapsed (s) | Additional Swapouts (MiB) | Observation |
|---|---|---:|---:|---|
| [R9A](evidence/R9A.json) | Per-layer tracing | 29.24 | 663.69 | Failed near final allocations |
| [R10B](evidence/R10B.json) | CPU pacing, 300 ms every 2 layers | 33.29 | 0.94 | Reached pre-enqueue boundary; not a completed step |
| [R10C](evidence/R10C.json) | Extended into first enqueue | 48.71 | 173.13 | Failed |
| [R11A](evidence/R11A.json) | Direct ConvRot/BF16 destination write | 22.25 | 0 | Reached pre-enqueue boundary |
| [R11B](evidence/R11B.json) | Extended into enqueue | 23.20 | 593.69 | Failed |
| [R12A](evidence/R12A.json) | Smaller GPU submission groups | 89.17 | 10.00 | First step probe completed/drained |
| [R13P](evidence/R13P.json) | H3AC direct preload experiment | 25.85 | 632.75 | Stopped near final blocks, no denoise |
| [R14A](evidence/R14A.json) | Combined staged approach, full GXS 8 s | 370.04 | 28.63 | 192-frame video verified |
| [R14B](evidence/R14B.json) | Nominally same configuration | 52.22 | 521.88 | Failed, no stability claim |

Elapsed in this table is the whole experiment/probe duration, not pure weight-load time. A probe exiting intentionally at a phase boundary is not a successful full video. CPU cadence (two layers, 300 ms) and GPU submission grouping (ten blocks in final tests) are independent knobs.

Direct conversion eliminated an intermediate BF16 copy. Four sampled matrices matched byte-for-byte; the H3AC preload audit separately matched INT8 data and scales for eight sampled matrices at the first and last blocks. See [conversion checks](evidence/conversion_checks.md). These sample checks do not establish whole-model output equivalence.

The earlier GXS 5 s comparison produced 124 frames in each completed run: [INT8 cache](evidence/cache_5s.json) 197.76 s / 0 MiB, [Resident GPU groups of 10](evidence/resident10_5s.json) 222.20 s / 1.38 MiB, [groups of 20](evidence/resident20_5s.json) 219.75 s / 14.88 MiB. A single 2.45 s difference is insufficient to favor the larger group. Resident was not universally faster than streaming.

## 3. Why simply retaining 50 blocks failed

Olivia's [empty-bank preload](evidence/Olivia_empty_bank.json) read existing H3AC data without submitting any image or prompt. The first 40 layers did not increase Swapouts, but the last allocation crossed the guard; terminal swap-out was ~810.25 MiB.

A [guided-bank probe](evidence/Olivia_guide_bank.json) instead followed the normal condition-then-Resident sequence and moved the fixed weight buffers to the bank before activations/denoise. The JSON records 32.93 s to preload-ready (outer wall-clock measurement). This succeeded in retaining the bank, but the next real image/prompt failed during text refinement before the weight-borrowing stage; terminal additional swap was ~353.34 MiB. The old 32.19 s narrative figure has no matching clock definition in the public JSON and is not used as the wall-time result.

These paths differ in implementation and phase order; the result does not prove that images are necessary to load fixed weights. The likely issue is overlapping fixed weights with condition-encoding memory peaks; residual temporary allocations remain a separate unverified possibility. Fixed transformer matrices are model-dependent, while request conditions, activations and layout are request-dependent.

## 4. Successful V4A: separate phases, share only fixed weights

Prepare both requests in separate contexts using original conditioning keys; then load 50 blocks once and borrow the same Metal backing objects for sequential denoise jobs. Release per-request workspaces between jobs and release the bank before independent VAE decoding. Never reuse an entire prepared request merely by bypassing the conditioning key.

Two 124-frame batches generated four verified clips. A separate 192-frame batch generated two latents and one verified clip. All three batches matched the same 600 backing-object identities within each pair and observed 50/0 original block-loader calls. The recorded bank size was 19,280,870,400 bytes. This is a logical buffer total, not a measured continuously resident physical footprint.

The measured post-conditioning, job-start-to-first-denoise window changed from 21.86 to 0.22 s, 22.07 to 0.22 s and 21.76 to 0.21 s (~99% lower). The actual savings in this window were 21.64, 21.85 and 21.55 s respectively. The [benchmarks](BENCHMARKS.md) retain condition precomputation and decoding in batch totals. No matched 8 s end-to-end comparison or 5-to-8 s same-process test was conducted.

## 5. How evidence was obtained

- **Timing:** monotonic engine timestamps, condition-ready, denoise start/ready, and independent decoder duration; outer wall time includes phase overhead. Distinguish whole batch wall time from a sum of one output's own compute stages and from the post-conditioning preparation window.
- **Memory and I/O:** system `vm_stat` Swapouts delta × system page size; later instrumentation samples approximately every 0.5 s. The early app traces are more coarsely sampled. System block-device counters include other activity and are not file-specific. Metal logical allocations and process footprint cannot be summed to infer physical residency.
- **Reuse:** capture/borrow instrumented per-layer/field backing-object identities, byte sizes and allocation generation; compare the maps and original loader counts. The public JSON preserves the aggregate matches, not all 600 per-field rows.
- **Condition integrity:** independent contexts and original cache keys; text, video condition and augmented video condition hashes matched across prepare/use. These hashes test the experimental round trip, not numerical equivalence with an unmodified engine.
- **Video:** AVFoundation full-frame decoding, frame count, dimensions, fps and increasing presentation timestamps, rather than mere existence of an MP4.

See [evidence index](EVIDENCE_INDEX.md), [technical references](REFERENCES.md), [reproduction](REPRODUCTION.md) and [limitations](LIMITATIONS.md). The document update uses existing records only; no new inference or regression tests were performed. Research and development were AI-assisted.
