# Technical references and scope

## Source baseline

- [H3cApp v0.14.2 source snapshot](https://github.com/JunzoKamahara/H3cApp/tree/1fd091059ac53f316f377a4b1ea6650b80c9f8cd): actual downstream baseline.
- [Core inference and prepared conditioning cache](https://github.com/JunzoKamahara/H3cApp/blob/1fd091059ac53f316f377a4b1ea6650b80c9f8cd/src/core/h3.c), [DiT setup and text refinement](https://github.com/JunzoKamahara/H3cApp/blob/1fd091059ac53f316f377a4b1ea6650b80c9f8cd/src/model/h3_dit_setup.c), [technical documentation](https://github.com/JunzoKamahara/H3cApp/blob/1fd091059ac53f316f377a4b1ea6650b80c9f8cd/docs/TECHNICAL.md). These locate the task-conditioning and weight-loading paths, not proof of the modified bank's correctness.
- [Original h3.c](https://github.com/antirez/h3.c): upstream engine; the tested downstream patch has not been ported or verified upstream.
- [Olivia Hybrid model source](https://huggingface.co/OliviaRossi/Minimax-H3-Hybrid-DMAD-PDMD): model terms apply independently of app code.

## External technical background

- Apple, [Metal Compute on MacBook Pro](https://developer.apple.com/videos/play/tech-talks/10580/): unified memory, GPU resource working sets and scheduling. Supports examining resource usage across command submissions rather than treating a suggested working set as a hard capacity.
- Apple, [MTLDevice.currentAllocatedSize](https://developer.apple.com/documentation/metal/mtldevice/currentallocatedsize) and [recommendedMaxWorkingSetSize](https://developer.apple.com/documentation/metal/mtldevice/recommendedmaxworkingsetsize): allocation accounting and suggested working set, not proof of the physical residence of every byte.
- Apple, [MTLCommandBuffer](https://developer.apple.com/documentation/metal/mtlcommandbuffer): command completion and resource lifetime are relevant when investigating temporary allocations and cleanup.
- Safetensors, [issue #758](https://github.com/safetensors/safetensors/issues/758): a reported mmap-related peak-memory problem on unified-memory devices. This is an analogy motivating scrutiny of duplicate file-backed and anonymous allocations, not evidence that H3cApp has the same bug.

These sources inform hypotheses. The experiments did not prove a particular macOS page-reclamation mechanism, nor test F_NOCACHE/MADV_DONTNEED as a production fix. External background is not a substitute for the recorded local measurements. See [research history](RESEARCH_HISTORY.md).
