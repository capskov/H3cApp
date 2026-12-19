# H3cApp issue #15: follow-up measurements on a 32 GB M5 Air

These are follow-up measurements from an independent 0.14.2-based experimental build, not results from current main. See the [original issue](https://github.com/JunzoKamahara/H3cApp/issues/15), [original benchmarks](../BENCHMARKS.md), and [technical report](../TECHNICAL_REPORT.md). The four supporting reports are in Chinese. For the color charts, download the HTML and open it locally. Reports contain no source images, prompts, videos, or weights.

| Model and path | First playable / completed MP4 | B from its own submission | Peak process footprint | Added system swapouts |
|---|---:|---:|---:|---:|
| Olivia, ready INT8 Cache | 197.96 s | 209.09 s | 5.76 GiB | 0 |
| Olivia, ready INT8 Cache + ~4 GiB resident | 210.73 s | 213.07 s | 9.72 GiB | 0 |
| Olivia, all 50 retained, interactive test L | 237.81 s | Aborted during Qwen encoding | — | A: 0; B: 256.88 MiB after cancellation |
| FL2VA Pruned Q5_0, ready INT8 Cache | 148.61 s | Not tested | 4.93 GiB | 0 |
| FL2VA Pruned Q5_0, native Resident | 163.95 s | Not tested | 21.35 GiB | 0 |
| HyperFlow Q8, native SSD Streaming | 305.80 s | 323.15 s | 5.80 GiB | 0 |
| HyperFlow Q8, full Resident | 279.13 s | 266.33 s | 19.53 GiB | 4.06 MiB |

For Olivia, the sum of per-request timings excluding the gap before submitting B is 407.05 s for ready INT8 Cache and 423.80 s for the 4 GiB hybrid. First-time INT8 cache creation took 28.60 s; the recorded time to first playable including creation and process handoff was ~227.32 s. There is no interactive all-resident both-playable result. Peak values are process physical footprint, not memory used by the entire Mac. The swap guard threshold is a cancellation trigger, not a hard cap before shutdown.

## Olivia: practical interactive use vs. batch reuse

[Stage-by-stage successful and failed runs](olivia-preconditioned-vs-interactive.html) and [4 GiB hybrid comparison](olivia-4gib-hybrid.md).

- The interactive run kept 50 fixed DiT blocks after A became playable; B stopped early in Qwen encoding, before reaching denoising. Disabling prefetch did not fix it. A standalone conditioning run, with DiT unloaded, peaked at ~4.94 GiB process footprint; that is not an additive memory requirement. Saved conditions are much smaller than peak working memory.
- The successful R1 and R2 batches computed both requests’ conditions before loading the weights, reused 600 Metal weight buffers, and decoded after releasing the bank. Both batches produced two 124-frame clips. Time to both including precompute and decoding, measured as compute-stage totals, was 425.12 s and 422.46 s (0.69 MiB and 0 added system swapouts); this does not establish time to first playable in the interactive workflow. A later batch retry hit the guard before the first denoise step.
- In the ~4 GiB hybrid, 11 blocks were retained and remaining blocks streamed from the same INT8 cache. Corresponding latents matched the ready INT8 outputs. The runs were not interleaved, so the small observed slowdown is not a proven regression. The larger 8 GiB variant was not tested.
- A follow-up should match both inputs across ordinary INT8 Cache and V4A; capture first/both playable timestamps, process footprint and system swapout deltas. Include retained weights in the memory plan for both jobs (maintainer suggestion: `plan_attention_cache = -1`); this report does not claim that correction was validated.

## Q5: full INT8 Cache vs native Resident

[Stages, parameters, and resource counters](q5-int8-vs-resident.html).

MiniMax H3 FL2VA Pruned Q5_0 (13.92 GB main weights), 384×672, 124 frames, Euler 4 steps with the same pi-H3 1.5 DWD adapter. Ready-cache output was 15.34 s faster, although denoising took 131.12 s vs 128.49 s in native Resident. With the one-time build included, INT8 Cache took 176.00 s vs 163.95 s. These are single measurements; latents differed. Both MP4s decoded. This is not a two-request weight-bank comparison.

## HyperFlow: full Resident vs native SSD Streaming

[Cold and changed-image stage tables](hyperflow-ssd-vs-resident.html).

HyperFlow Q8 (14.93 GB, 47 native blocks), 384×672, 124 frames, 6 steps, no pi adapter. The tested standard H3AC builder could not handle this model’s factorized weights. The comparison is **not against INT8 Cache**. Resident saved 26.67 s on A and 56.82 s on B compared with native SSD Streaming. Latent hashes differed across paths. The separate 30+20 loading experiment used Olivia; it is not part of this HyperFlow comparison.

## Open question

On machines with headroom, would keeping a small group of INT8 cache blocks resident be more useful if the retained blocks were contiguous and submitted together? The current 4 GiB result did not show a speedup; CPU/GPU wait and prefetch timing should be measured before choosing an 8 GiB budget.
