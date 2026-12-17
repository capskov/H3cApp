# H3cApp DiT Weight Bank
**Reusable Metal Weight Buffers for Memory-Constrained Apple Silicon**

Experimental proof of concept on H3cApp 0.14.2, commit 1fd091059ac53f316f377a4b1ea6650b80c9f8cd.
On a 32 GB M5 MacBook Air, two requests with independent, precomputed conditioning reused the same 600 Metal weight backing objects. The second request loaded zero of the 50 DiT blocks. The measured repeated pre-denoise preparation stage dropped by approximately 99%, after conditioning was already computed. This is not an end-to-end speedup claim.

[Technical report](TECHNICAL_REPORT.md) · [Benchmarks](BENCHMARKS.md) · [Reproduction](REPRODUCTION.md) · [Research history](RESEARCH_HISTORY.md) · [Limitations](LIMITATIONS.md) · [Integration notes](INTEGRATION_NOTES.md)

No images, video, model weights, or private input prompts are included. This branch is not a packaged app or a production-ready integration.
