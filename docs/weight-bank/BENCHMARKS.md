# Benchmarks
M5 MacBook Air, 32 GB, arm64, macOS 27.3; Olivia Hybrid INT8 / FL2VA; 384×672, 24 fps, Euler, Quality, 4 steps, 50 layers, audio shift 4, reuse 1, seed 368041. No added LoRA or precision reduction. CPU pacing: 300 ms every two layers; GPU submission: ten blocks per group. Swap figures are incremental system-wide Swapouts, not process-specific SSD writes.

| Batch | Initial prep | Reused prep | Prep reduction | Measured compute total | Added swap |
|---|---:|---:|---:|---:|---:|
| 5 s R1 | 21.86 s | 0.22 s | 98.99% | 425.12 s | 0.69 MiB |
| 5 s R2 | 22.07 s | 0.22 s | 99.00% | 422.46 s | 0 MiB |
| 8 s | 21.76 s | 0.21 s | 99.03% | 688.34 s | 4.56 MiB |

Prep means job start to first denoise, using conditions already computed. R1 and R2 each produced two 124-frame verified clips. Their latent stages (including both condition precomputations) took 305.72 s and 302.94 s, and decoding took 119.40 s and 119.52 s. The 8 s batch generated two 192-frame latents and decoded **one** verified 192-frame video. Its first output's own compute stages summed to 394.23 s, including its own precomputation; from final weight load to output compute was 361.71 s. Both figures exclude waiting for the other latent. Neither is the wall time of getting a video from the full batch.

Historical Olivia 5 s first matched input: 220.70 s on INT8 Cache versus 218.46 s for the first V4A clip's own stages (~1.0% lower); these are different backends/measurement contexts, not a strict A/B test. No matching 8 s end-to-end INT8 Cache control, so no end-to-end speedup percentage is claimed.

## Stage breakdown and provenance

| Batch | Condition A (s) | Condition B (s) | Denoise A incl. cold prep (s) | Denoise B incl. reuse prep (s) | Decoder total (s) | Prep savings (s) |
|---|---:|---:|---:|---:|---:|---:|
| 5 s R1 | 10.32 | 8.67 | 147.68 | 138.08 | 119.40 | 21.64 |
| 5 s R2 | 10.11 | 8.68 | 149.13 | 134.81 | 119.52 | 21.85 |
| 8 s | 11.12 | 9.74 | 280.10 | 283.07 | 103.01 (A only) | 21.55 |

Rounded stage times may not sum exactly to outer measured wall time. The 8 s first block-load sequence completed at 21.40 s into the first denoise job according to the original technical report; first-denoise timing was 21.76 s. Neither is an all-task startup time. The three published prep pairs are transcribed from the original verified technical report; the public V4A JSONs contain overall stages and reuse/condition aggregates but not every first-step timestamp. Do not claim the pairs can be independently recomputed solely from these JSON files. See [evidence index](EVIDENCE_INDEX.md) for exact provenance and outstanding evidence gaps.
