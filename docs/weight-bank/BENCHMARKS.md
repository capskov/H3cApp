# Benchmarks
M5 MacBook Air, 32 GB, arm64, macOS 27.3; Olivia Hybrid INT8 / FL2VA; 384×672, 24 fps, Euler, Quality, 4 steps, 50 layers, audio shift 4, reuse 1, seed 368041. No added LoRA or precision reduction. CPU pacing: 300 ms every two layers; GPU submission: ten blocks per group. Swap figures are incremental system-wide Swapouts, not process-specific SSD writes.

| Batch | Initial prep | Reused prep | Prep reduction | Measured compute total | Added swap |
|---|---:|---:|---:|---:|---:|
| 5 s R1 | 21.86 s | 0.22 s | 98.99% | 425.12 s | 0.69 MiB |
| 5 s R2 | 22.07 s | 0.22 s | 99.00% | 422.46 s | 0 MiB |
| 8 s | 21.76 s | 0.21 s | 99.03% | 688.34 s | 4.56 MiB |

Prep means job start to first denoise, using conditions already computed. R1 and R2 each produced two 124-frame verified clips. Their latent stages (including both condition precomputations) took 305.72 s and 302.94 s, and decoding took 119.40 s and 119.52 s. The 8 s batch generated two 192-frame latents and decoded **one** verified 192-frame video. Its first output's own compute stages summed to 394.23 s, including its own precomputation; from final weight load to output compute was 361.71 s. Both figures exclude waiting for the other latent. Neither is the wall time of getting a video from the full batch.

Historical Olivia 5 s first matched input: 220.70 s on INT8 Cache versus 218.46 s for the first V4A clip's own stages (~1.0% lower); these are different backends/measurement contexts, not a strict A/B test. No matching 8 s end-to-end INT8 Cache control, so no end-to-end speedup percentage is claimed.
