# Controlled reproduction (review draft)
- Match commit `1fd091059ac53f316f377a4b1ea6650b80c9f8cd`. Inspect the experimental diff before applying. Build independently on Apple Silicon with `make -j3 build/bin/h3_generate_cli build/h3_shaders.metal`; keep the original installed app unchanged.
- Provide a legitimately obtained, dense FL2VA Olivia model and that model's existing, complete, matching H3AC v3 INT8 cache. The files are not included. Use two approved public or synthetic images and write two distinct, plain one-line prompts. No LoRA/overlay in this variant.
- Work from the directory containing h3_shaders.metal. Pass to the CLI: `./h3_generate_cli --v4a-precomputed-batch "$MODEL_DIR" "$EXISTING_INT8_CACHE"`. Feed six text lines on standard input: image A absolute path, prompt A, new output A .h3lt path, image B absolute path, prompt B, new output B .h3lt path.
- Set GXS_TRACE=1, H3_DIT_COMMAND_BLOCKS=10, H3_QWEN_PREFETCH_DEPTH=1 and GXS_V4A_FRAMES=124 (or 192 for the separate 8 s batch). The tested CLI sets GXS_PACE_MS=300 internally in the denoise pass. Set GXS_SWAP_BASE_PAGES to the start reading of vm_stat Swapouts and monitor the machine externally; request stop if cumulative delta reaches 128 MiB (the sampled actual can exceed the threshold). Run two jobs serially, watch for V4A_PREP_READY and V4A_DENOISE_READY, and compare the V4A_BUFFER capture/borrow entries, generation=1, by layer/field/id/bytes. Expect 600 identities, and 0 new original core block loads in job B. These IDs are process-local.
- This batch entry point writes latents, not MP4. Decode after the bank is released using tools/weight-bank/decode_h3lt.c linked with the core object files, checking 124 decoded frames; compare generated latent hashes under explicitly matched runs. For a public PR, replace the experiment's process-global bank and environment switches with explicit scoped ownership and add a reproducible small fixture.

The model source is [OliviaRossi/Minimax-H3-Hybrid-DMAD-PDMD](https://huggingface.co/OliviaRossi/Minimax-H3-Hybrid-DMAD-PDMD). Follow model terms separately from the application license. The shader is resolved relative to the process working directory; in the verified build it was alongside the CLI in build/bin. Locate it and use that directory for both generation and decoding.

Build the supplied decoder from the repository root after building the CLI:

~~~sh
clang -std=c11 -D_DARWIN_C_SOURCE -mmacosx-version-min=15.0 -O2 -Iinclude \
  -Isrc/core -Isrc/io -Isrc/model -Isrc/gpu -Isrc/upscale -Isrc/llm \
  -c tools/weight-bank/decode_h3lt.c -o build/decode_h3lt.o
objs=()
for obj in build/obj/*.o; do
  [[ ${obj##*/} == h3_generate_cli.o ]] || objs+=("$obj")
done
clang -o build/bin/decode_h3lt build/decode_h3lt.o "${objs[@]}" \
  -framework Foundation -framework Metal -framework MetalPerformanceShaders \
  -framework MetalPerformanceShadersGraph -framework Accelerate -framework AVFoundation \
  -framework CoreMedia -framework CoreVideo -framework CoreAudio -framework CoreGraphics \
  -framework ImageIO -licucore -lm -mmacosx-version-min=15.0
cd build/bin
./decode_h3lt "$MODEL_DIR" "$LATENT_PATH" "$OUTPUT_MP4"
~~~

The source checks the latent header and frame count. Verify final frame count, resolution, frame rate and audio on the decoded MP4 independently. Inputs must use caller-supplied approved images. These public instructions are adapted from the already-run local commands; no new generation was commissioned for publication.

## Reading the results

Use the experiment's own source and [evidence index](EVIDENCE_INDEX.md) to distinguish phase-boundary probes from full clips. The published instructions are adapted from local tested commands; the public substitute input examples and full same-request regression have not been run. No new inference was performed during the documentation update. Refer to [benchmarks](BENCHMARKS.md) for timing definitions and [limitations](LIMITATIONS.md) before comparing results.
