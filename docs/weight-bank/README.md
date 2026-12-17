# H3cApp DiT Weight Bank
**Reusable Metal Weight Buffers for Memory-Constrained Apple Silicon**

Experimental proof of concept on H3cApp 0.14.2, commit 1fd091059ac53f316f377a4b1ea6650b80c9f8cd.
On a 32 GB M5 MacBook Air, two requests with independent, precomputed conditioning reused the same 600 Metal weight backing objects. The second request loaded zero of the 50 DiT blocks. The measured repeated pre-denoise preparation stage dropped by approximately 99%, after conditioning was already computed. This is not an end-to-end speedup claim.

[Technical report](TECHNICAL_REPORT.md) · [Benchmarks](BENCHMARKS.md) · [Reproduction](REPRODUCTION.md) · [Research history](RESEARCH_HISTORY.md) · [Limitations](LIMITATIONS.md) · [Integration notes](INTEGRATION_NOTES.md)

No images, video, model weights, or private input prompts are included. This branch is not a packaged app or a production-ready integration.

## Research and evidence index

- [Research history (English)](RESEARCH_HISTORY.md) / [完整研究历史（中文）](HISTORY.zh-CN.md): discovery, failed approaches, intermediate results, methods and final batch workflow.
- [Technical report (English)](TECHNICAL_REPORT.md) / [技术报告（中文）](REPORT.zh-CN.md).
- [Benchmarks](BENCHMARKS.md): measured timings and explicit denominators.
- [Evidence index](EVIDENCE_INDEX.md): maps claims and experiment IDs to sanitized numerical records, including early Resident failures.
- [Technical references](REFERENCES.md): source baseline and external background; hypotheses are distinguished from measurements.
- [Reproduction](REPRODUCTION.md), [limitations](LIMITATIONS.md), [integration notes](INTEGRATION_NOTES.md).

Original experimental code snapshot: [b669efb](https://github.com/capskov/H3cApp/commit/b669efbfd06fcde9a97e4bd914853e0b378bf9db). The documentation supplement does not change the tested engine or introduce new benchmarks.

Upstream communication: [H3cApp #15](https://github.com/JunzoKamahara/H3cApp/issues/15), [h3.c #102](https://github.com/antirez/h3.c/issues/102). The latter is a research note, not a claim of upstream compatibility.
