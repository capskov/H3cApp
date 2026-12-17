// Plain-C generation driver, mirroring native/H3Spike/Sources/H3Spike/main.swift
// closely enough to reproduce the same run, but without Swift/SwiftPM - built
// to sidestep a real, still-unexplained interaction between the Swift runtime
// and ccv's Metal shader JIT-compilation (see docs/plans/SPEEDUP_ROADMAP.md item 5):
// the exact same H3_ATTENTION_BACKEND=ccv_dense call that works from a plain
// C or Objective-C++ process fails with a garbled/corrupted-looking Metal
// shader compile error every time it is made from H3Spike (a Swift binary),
// even in the most minimal possible reproduction (no model loaded, called
// immediately after h3_gpu_create). Root cause not found after extensive
// isolation (ruled out: GPU memory pressure up to ~62GB in both few-large and
// many-small buffer patterns, buffer array size bugs, h3's own shader library
// being compiled first, thread races, matching -mmacosx-version-min, and
// merely linking libswiftXPC/libswiftCore without an actual Swift runtime).
// This tool lets real end-to-end generation-level validation proceed without
// waiting on that root cause.
//
// Build: see tools/ccv_eval/README.md (same CCV_DIR pattern as the Makefile).
// Usage: same env vars as H3Spike (H3SPIKE_SIZE/FRAMES/STEPS/SEED/...),
//   H3_ATTENTION_BACKEND=ccv_dense to select the experimental backend,
//   H3SPIKE_DUMP=<path> to also write raw packed RGB24 frames for PSNR
//   comparison against a baseline run, plus this repo's other H3_* env
//   vars (H3_ATTENTION_CACHE, H3_DUMP_ATTENTION_QKV, etc.) all work as-is
//   since this drives the exact same public h3.h API H3Spike does.
#include "h3.h"
#include "h3_codecopsd.h"
#include "h3_gpu.h"
#include "h3_resident_probe.h"
#include "h3_dit_private.h"
#include "h3_metal.h"
#include "h3_host.h"
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>

static double now(void) {
    struct timespec ts;
    clock_gettime(CLOCK_MONOTONIC, &ts);
    return (double)ts.tv_sec + (double)ts.tv_nsec / 1e9;
}
static double g_start;

static FILE *g_dump = NULL;
static int g_frames_received = 0;
static int g_previews_received = 0;

static int on_progress(const char *phase, int completed, int total, void *opaque) {
    (void)opaque;
    printf("[%7.2fs] [progress] %s %d/%d\n", now() - g_start, phase, completed, total);
    return h3_resident_probe(NULL, phase, completed, 0);
}

static int on_frame(const h3_frame *frame, void *opaque) {
    (void)opaque;
    if (frame->denoise_step >= 0) {
        g_previews_received++;
        printf("[preview] denoise step %d/%d\n", frame->denoise_step + 1, frame->denoise_steps);
        return 0;
    }
    g_frames_received++;
    printf("[%7.2fs] [frame] %d/%d\n", now() - g_start, frame->frame_index + 1, frame->frame_count);
    if (g_dump && frame->rgb) {
        int row_bytes = frame->width * 3;
        for (int row = 0; row < frame->height; row++)
            fwrite(frame->rgb + (size_t)row * frame->stride, 1, (size_t)row_bytes, g_dump);
    }
    return 0;
}


/* CodecOPSD development harness (docs/plans/CODECOPSD_SPEC.ja.md, unit 1):
 * H3SPIKE_CODECOPSD=1 runs h3_generate_ex with CodecOPSD on; without
 * masks every reference row is kept (through the compaction path).
 * H3SPIKE_CODECOPSD_MASKS=<file>: one line per masked reference,
 * "<reference index, 0-based>: <0/1 characters>" (spaces ignored), the
 * characters in DiT row order (t, y, x). */
static h3_codecopsd_mask g_masks[H3_CODECOPSD_MAX_REFERENCES];
static size_t g_mask_count;

static int read_masks(const char *path) {
    FILE *file = fopen(path, "r");
    if (!file) { fprintf(stderr, "cannot open %s\n", path); return 0; }
    char *line = NULL;
    size_t capacity = 0;
    ssize_t length;
    while ((length = getline(&line, &capacity, file)) > 0) {
        char *colon = strchr(line, ':');
        if (!colon || line[0] == '#') continue;
        if (g_mask_count == H3_CODECOPSD_MAX_REFERENCES) break;
        uint8_t *keep = malloc((size_t)length);
        size_t count = 0;
        for (char *c = colon + 1; *c; c++)
            if (*c == '0' || *c == '1') keep[count++] = (uint8_t)(*c - '0');
        g_masks[g_mask_count++] = (h3_codecopsd_mask){
            (size_t)strtoul(line, NULL, 10), keep, count};
    }
    free(line);
    fclose(file);
    return 1;
}

static int env_int(const char *name, int fallback) {
    const char *v = getenv(name);
    return v && *v ? atoi(v) : fallback;
}

static int run_weight_bank(const char *model, const char *cache, int guide) {
    char weights[4096], error[512]={0};
    setvbuf(stdout,NULL,_IOLBF,0);
    g_start=now();
    setenv("H3_ATTENTION_CACHE",cache,1);
    setenv("GXS_PRELOAD_CACHE","1",1);
    setenv("GXS_WEIGHT_BANK","1",1);
    snprintf(weights,sizeof(weights),"%s/FL2VA/transformer",model);
    if (!guide) {
        if (!h3_lab_bank_preload(weights,cache,error,sizeof(error))) {
            fprintf(stderr,"BANK_FAILED %s\n",error); return 1;
        }
        printf("BANK_READY seconds=%.6f layers=50\n",now()-g_start);
    } else {
        unsetenv("H3_ATTENTION_CACHE"); unsetenv("GXS_PRELOAD_CACHE");
        unsetenv("GXS_WEIGHT_BANK"); setenv("GXS_CAPTURE_GUIDE","1",1);
        setenv("GXS_PACE_MS","300",1);
    }
    h3_ctx *ctx=h3_load_dir(model);
    if (!ctx) {h3_lab_bank_free(); return 1;}
    char *image=NULL,*prompt=NULL,*output=NULL; size_t a=0,b=0,c=0;
    int status=0,job=0;
    while (getline(&image,&a,stdin)>0) {
        if (getline(&prompt,&b,stdin)<=0 || getline(&output,&c,stdin)<=0) {status=1;break;}
        image[strcspn(image,"\r\n")]=0;prompt[strcspn(prompt,"\r\n")]=0;output[strcspn(output,"\r\n")]=0;
        if (!*image || !*prompt || !*output) {status=1;break;}
        const int guiding=guide && !h3_lab_bank_is_ready();
        g_start=now(); if(!guiding) job++;
        if (h3_resident_probe(NULL,guiding?"guide_start":"bank_job_start",job,0)) {status=1;break;}
        if (guiding) printf("BANK_GUIDE_START\n"); else printf("BANK_JOB_START %d\n",job);
        h3_params params=H3_PARAMS_DEFAULT;
        params.first_frame=image; params.output_path=output;
        params.width=384; params.height=672; params.frames=124; params.steps=4;
        params.seed=368041; params.dit_layers=50;params.core_reuse=1;
        params.denoise_reuse=1;params.audio_sigma_shift=4;
        params.sampler=H3_SAMPLER_EULER;params.on_progress=on_progress;
        h3_result *result=h3_generate(ctx,prompt,&params);
        if (guiding) {
            if (result) h3_result_free(result);
            if (!h3_lab_bank_is_ready()) {
                fprintf(stderr,"BANK_GUIDE_FAILED %s\n",h3_last_error(ctx));
                status=1; break;
            }
            unsetenv("GXS_CAPTURE_GUIDE");
            setenv("H3_ATTENTION_CACHE",cache,1);
            setenv("GXS_PRELOAD_CACHE","1",1);
            setenv("GXS_WEIGHT_BANK","1",1);
            printf("BANK_READY seconds=%.6f layers=50 guide_discarded=1\n",now()-g_start);
            continue;
        }
        if (!result) {
            fprintf(stderr,"BANK_JOB_FAILED %d %s\n",job,h3_last_error(ctx));
            status=1;break;
        }
        printf("BANK_JOB_READY %d seconds=%.6f frames=%d fps=%d\n",job,now()-g_start,result->frames,result->fps);
        h3_result_free(result);
    }
    free(image);free(prompt);free(output);
    h3_free(ctx);h3_lab_bank_free();
    return status;
}

static int run_v4a(const char *model, const char *cache) {
    setvbuf(stdout,NULL,_IOLBF,0);
    h3_ctx *ctx[2]={NULL,NULL};
    char *line[6]={NULL,NULL,NULL,NULL,NULL,NULL};
    size_t cap[6]={0,0,0,0,0,0};
    int status=1;
    h3_params params[2]={H3_PARAMS_DEFAULT,H3_PARAMS_DEFAULT};
    for(int i=0;i<6;i++) {
        if(getline(&line[i],&cap[i],stdin)<=0) goto done;
        line[i][strcspn(line[i],"\r\n")]=0;
        if(!line[i][0]) goto done;
    }
    unsetenv("H3_ATTENTION_CACHE");
    unsetenv("GXS_PRELOAD_CACHE");
    unsetenv("GXS_WEIGHT_BANK");
    setenv("H3_DEBUG_HASHES","1",1);
    for (int j=0;j<2;j++) {
        ctx[j]=h3_load_dir(model);
        if(!ctx[j]) goto done;
        h3_cache_set_targets(ctx[j],H3_CACHE_CONDITIONING|H3_CACHE_REFINED_TEXT|H3_CACHE_ADALN);
        h3_params *p=&params[j];
        p->width=384;p->height=672;p->frames=env_int("GXS_V4A_FRAMES",124);p->steps=4;p->dit_layers=50;
        if(p->frames!=124 && p->frames!=192)goto done;
        p->seed=368041;p->sampler=H3_SAMPLER_EULER;p->audio_sigma_shift=4;p->core_reuse=1;p->denoise_reuse=1;
        p->first_frame=line[j*3];p->save_latent_path=line[j*3+2];p->on_progress=on_progress;
        g_start=now();
        printf("V4A_PREP_START request=%d\n",j+1);
        fprintf(stderr,"V4A_PHASE PREP request=%d\n",j+1);
        setenv("GXS_V4A_PREP_ONLY","1",1);
        void *pool=h3_autorelease_push();
        h3_result *result=h3_generate(ctx[j],line[j*3+1],p);
        if(result) h3_result_free(result);
        h3_autorelease_pop(pool);
        const char *err=h3_last_error(ctx[j]);
        if(!err || !strstr(err,"V4A precompute complete")) {fprintf(stderr,"V4A_PREP_FAILED %s\n",err?err:"unknown");goto done;}
        printf("V4A_PREP_READY request=%d seconds=%.6f\n",j+1,now()-g_start);
    }
    unsetenv("GXS_V4A_PREP_ONLY");
    setenv("GXS_V4A_REQUIRE_CONDITION_HIT","1",1);
    setenv("GXS_V4A_LATENT_ONLY","1",1);
    setenv("GXS_PACE_MS","300",1);
    setenv("GXS_V4A_CAPTURE_AND_RUN","1",1);
    for(int j=0;j<2;j++) {
        g_start=now();
        printf("V4A_DENOISE_START request=%d\n",j+1);
        fprintf(stderr,"V4A_PHASE DENOISE request=%d\n",j+1);
        void *pool=h3_autorelease_push();
        h3_result *result=h3_generate(ctx[j],line[j*3+1],&params[j]);
        if(result) h3_result_free(result);
        h3_autorelease_pop(pool);
        const char *err=h3_last_error(ctx[j]);
        if(!err || !strstr(err,"V4A latent saved")) {fprintf(stderr,"V4A_DENOISE_FAILED %s\n",err?err:"unknown");goto done;}
        printf("V4A_DENOISE_READY request=%d seconds=%.6f\n",j+1,now()-g_start);
        if(!j) {
            unsetenv("GXS_V4A_CAPTURE_AND_RUN");
            setenv("H3_ATTENTION_CACHE",cache,1);
            setenv("GXS_PRELOAD_CACHE","1",1);setenv("GXS_WEIGHT_BANK","1",1);
        }
    }
    status=0;
done:
    for(int i=0;i<6;i++)free(line[i]);
    for(int j=0;j<2;j++)if(ctx[j])h3_free(ctx[j]);
    h3_lab_bank_free();
    return status;
}

int main(int argc, char **argv) {
    if (argc==4 && !strcmp(argv[1],"--v4a-precomputed-batch"))
        return run_v4a(argv[2],argv[3]);
    if (argc==4 && !strcmp(argv[1],"--weight-bank"))
        return run_weight_bank(argv[2],argv[3],0);
    if (argc==4 && !strcmp(argv[1],"--weight-bank-guide"))
        return run_weight_bank(argv[2],argv[3],1);
    g_start = now();
    setvbuf(stdout, NULL, _IOLBF, 0);

    const char *model_dir = argc > 1 ? argv[1] : NULL;
    char default_model_dir[1024];
    if (!model_dir) {
        snprintf(default_model_dir, sizeof(default_model_dir), "%s/models/MiniMax-H3",
                 getenv("HOME") ? getenv("HOME") : "");
        model_dir = default_model_dir;
    }
    const char *output_path = argc > 2 ? argv[2] : "/tmp/h3cli_output.mp4";
    const char *prompt = argc > 3 ? argv[3] : "A cat playing with a ball of yarn.";

    printf("== h3c-app plain-C generation CLI ==\n");
    printf("Model dir: %s\n", model_dir);

    h3_ctx *ctx = h3_load_dir(model_dir);
    if (!ctx) { fprintf(stderr, "h3_load_dir returned NULL\n"); return 1; }

    const h3_device_info *device = h3_device(ctx);
    if (device) {
        printf("Device: %s (%s)\n", device->name, device->architecture);
        printf("  unified memory: %d, metal4: %d\n", device->unified_memory, device->metal4);
    }
    const h3_model_info *model = h3_model(ctx);
    if (model) {
        printf("FL2VA transformer: %llu bytes, %zu tensors\n",
               (unsigned long long)model->fl2va_transformer.bytes,
               model->fl2va_transformer.tensors);
    }

    if (!getenv("GXS_TRACE") && !getenv("H3_ATTENTION_CACHE") && !getenv("H3SPIKE_SSD")) {
        char cache_path[1024];
        snprintf(cache_path, sizeof(cache_path), "%s/models/cache/dit_int8_v2.cache",
                 getenv("HOME") ? getenv("HOME") : "");
        setenv("H3_ATTENTION_CACHE", cache_path, 0);
    }

    const char *dump_path = getenv("H3SPIKE_DUMP");
    if (dump_path) g_dump = fopen(dump_path, "wb");

    h3_params params = H3_PARAMS_DEFAULT;
    params.output_path = output_path;
    int size = env_int("H3SPIKE_SIZE", 256);
    params.width = env_int("H3SPIKE_WIDTH", size);
    params.height = env_int("H3SPIKE_HEIGHT", size);
    params.first_frame = getenv("H3SPIKE_FIRST_FRAME");
    params.last_frame = getenv("H3SPIKE_LAST_FRAME");
    /* Forced audio (lip sync): H3SPIKE_FORCED_AUDIO=<file>, optional
     * H3SPIKE_FORCED_AUDIO_OFFSET=<seconds>. */
    params.forced_audio_path = getenv("H3SPIKE_FORCED_AUDIO");
    if (getenv("H3SPIKE_FORCED_AUDIO_OFFSET"))
        params.forced_audio_offset = atof(getenv("H3SPIKE_FORCED_AUDIO_OFFSET"));
    /* Clip continuation: H3SPIKE_SAVE_LATENT=<file> keeps this clip's
     * latents; H3SPIKE_CONTINUE_LATENT=<file> continues one (pinning
     * H3SPIKE_CONTINUE_FRAMES, default 22, and optionally
     * H3SPIKE_CONTINUE_AUDIO_FRAMES of sound). */
    params.save_latent_path = getenv("H3SPIKE_SAVE_LATENT");
    params.continue_latent_path = getenv("H3SPIKE_CONTINUE_LATENT");
    params.continue_frames = env_int("H3SPIKE_CONTINUE_FRAMES", 22);
    params.continue_audio_frames = env_int("H3SPIKE_CONTINUE_AUDIO_FRAMES", 0);
    params.frames = env_int("H3SPIKE_FRAMES", 9);
    params.steps = env_int("H3SPIKE_STEPS", 4);
    params.seed = (uint64_t)env_int("H3SPIKE_SEED", 42);
    params.dit_layers = env_int("H3SPIKE_LAYERS", 50);
    params.ssd_streaming = getenv("H3SPIKE_SSD") && !strcmp(getenv("H3SPIKE_SSD"), "1");
    params.denoise_reuse = env_int("H3SPIKE_REUSE", 1);
    params.core_reuse = env_int("H3SPIKE_CORE_REUSE", 1);
    params.token_reduction = env_int("H3SPIKE_TOKEN_REDUCTION", 0);
    params.fast_attention = env_int("H3SPIKE_FAST_ATTENTION", 0);
    params.sparse_attention = env_int("H3SPIKE_SOL", 0);
    if (getenv("H3SPIKE_SOL_TAU"))
        params.sparse_attention_tau = (float)atof(getenv("H3SPIKE_SOL_TAU"));
    params.use_int8_row_fc2 = env_int("H3SPIKE_INT8_ROW_FC2", 0);
    /* Ref2VA with one reference image: H3SPIKE_REF_IMAGE=<file>. */
    h3_reference reference = {H3_REFERENCE_IMAGE, getenv("H3SPIKE_REF_IMAGE"),
                              NULL, 0};
    if (reference.path && *reference.path) {
        params.references = &reference;
        params.reference_count = 1;
    }
    /* Several references: H3SPIKE_REF_IMAGES=<file>;<file>;... in order;
     * "video:<file>" is a video, "video+audio:<file>" a video with its
     * own sound. */
    static h3_reference references[8];
    if (getenv("H3SPIKE_REF_IMAGES") && *getenv("H3SPIKE_REF_IMAGES")) {
        char *list = strdup(getenv("H3SPIKE_REF_IMAGES"));
        size_t count = 0;
        for (char *item = strtok(list, ";"); item && count < 8;
             item = strtok(NULL, ";")) {
            memset(&references[count], 0, sizeof(references[count]));
            references[count].kind = H3_REFERENCE_IMAGE;
            if (!strncmp(item, "video:", 6)) {
                references[count].kind = H3_REFERENCE_VIDEO;
                item += 6;
            } else if (!strncmp(item, "video+audio:", 12)) {
                references[count].kind = H3_REFERENCE_VIDEO;
                references[count].include_embedded_audio = 1;
                item += 12;
            }
            references[count++].path = item;   /* list is kept alive for the run */
        }
        params.references = references;
        params.reference_count = count;
    }
    /* One LoRA: H3SPIKE_LORA=<file>, H3SPIKE_LORA_STRENGTH (default 1);
     * H3SPIKE_SAMPLER=1 for the re-noise step rule, H3SPIKE_AUDIO_SHIFT. */
    h3_lora lora = {getenv("H3SPIKE_LORA"),
                    getenv("H3SPIKE_LORA_STRENGTH") ?
                        (float)atof(getenv("H3SPIKE_LORA_STRENGTH")) : 1.0f};
    if (lora.path && *lora.path) {
        params.loras = &lora;
        params.lora_count = 1;
    }
    /* Several: H3SPIKE_LORAS=<file>[@strength];<file>[@strength];... */
    static h3_lora loras[8];   /* H3_MAX_LORAS */
    if (getenv("H3SPIKE_LORAS") && *getenv("H3SPIKE_LORAS")) {
        char *list = strdup(getenv("H3SPIKE_LORAS"));
        size_t count = 0;
        for (char *item = strtok(list, ";"); item && count < 8;
             item = strtok(NULL, ";")) {
            char *at = strrchr(item, '@');
            loras[count].strength = 1.0f;
            if (at && at[1] && strspn(at + 1, "0123456789.-") == strlen(at + 1)) {
                loras[count].strength = (float)atof(at + 1);
                *at = '\0';
            }
            loras[count++].path = item;   /* list is kept alive for the run */
        }
        params.loras = loras;
        params.lora_count = count;
    }
    params.sampler = env_int("H3SPIKE_SAMPLER", params.sampler);
    /* Regeneration: H3SPIKE_INITIAL_LATENT=<.h3lt at this exact size/frames>
     * and H3SPIKE_SIGMAS=0.909375,0.857143,0.666667,0 (steps + 1 values;
     * H3SPIKE_STEPS is set from the list). */
    params.initial_latent_path = getenv("H3SPIKE_INITIAL_LATENT");
    static float sigmas[H3_MAX_STEPS + 1];
    if (getenv("H3SPIKE_SIGMAS") && *getenv("H3SPIKE_SIGMAS")) {
        char *list = strdup(getenv("H3SPIKE_SIGMAS"));
        int count = 0;
        for (char *item = strtok(list, ", "); item && count <= H3_MAX_STEPS;
             item = strtok(NULL, ", "))
            sigmas[count++] = (float)atof(item);
        free(list);
        params.video_sigmas = sigmas;
        params.video_sigma_count = count;
        params.steps = count - 1;
    }
    if (getenv("H3SPIKE_AUDIO_SHIFT"))
        params.audio_sigma_shift = (float)atof(getenv("H3SPIKE_AUDIO_SHIFT"));
    /* H3SPIKE_REF_IMAGE_SIZE=max: pictures up to a 2048 short edge. */
    params.reference_image_size = getenv("H3SPIKE_REF_IMAGE_SIZE") &&
        !strcmp(getenv("H3SPIKE_REF_IMAGE_SIZE"), "max") ?
        H3_REFERENCE_IMAGE_MAX : H3_REFERENCE_IMAGE_MATCH;
    if (getenv("GXS_TRACE")) params.plan_attention_cache = -1;
    params.on_progress = on_progress;
    params.on_frame = on_frame;
    params.callback_opaque = NULL;

    printf("Generating %dx%d, %d frames, %d steps...\n", params.width, params.height,
           params.frames, params.steps);
    h3_codecopsd_config codec = {sizeof(codec), H3_CODECOPSD_PROFILE_VERSION,
                                 0.0f, NULL, 0, NULL, 0, 0};
    /* H3SPIKE_CODECOPSD_LORA=<adapter>, H3SPIKE_CODECOPSD_STRENGTH (1). */
    codec.adapter_path = getenv("H3SPIKE_CODECOPSD_LORA");
    if (codec.adapter_path && *codec.adapter_path)
        codec.strength = getenv("H3SPIKE_CODECOPSD_STRENGTH") ?
            (float)atof(getenv("H3SPIKE_CODECOPSD_STRENGTH")) : 1.0f;
    h3_codecopsd_stats codec_stats;
    memset(&codec_stats, 0, sizeof(codec_stats));
    codec_stats.struct_size = sizeof(codec_stats);
    int codecopsd = env_int("H3SPIKE_CODECOPSD", 0);
    /* H3SPIKE_CODECOPSD_MASK=v1|v2: native picture masks;
     * H3SPIKE_CODECOPSD_VLM=1: the text encoder reads only their tokens. */
    const char *mask_method = getenv("H3SPIKE_CODECOPSD_MASK");
    codec.mask_method = !mask_method ? 0 : !strcmp(mask_method, "v2") ? 2u :
                        !strcmp(mask_method, "v1") ? 1u : 0u;
    codec.prune_text_encoder = (uint32_t)env_int("H3SPIKE_CODECOPSD_VLM", 0);
    if (codecopsd && getenv("H3SPIKE_CODECOPSD_MASKS")) {
        if (!read_masks(getenv("H3SPIKE_CODECOPSD_MASKS"))) return 1;
        codec.masks = g_masks;
        codec.mask_count = g_mask_count;
    }
    h3_result *result = codecopsd
        ? h3_generate_ex(ctx, prompt, &params, &codec, &codec_stats)
        : h3_generate(ctx, prompt, &params);
    if (result && codecopsd) {
        printf("CodecOPSD: DiT %zu -> %zu rows, text %zu -> %zu rows\n",
               codec_stats.dit_sequence_before, codec_stats.dit_sequence_after,
               codec_stats.text_rows_before, codec_stats.text_rows_after);
        for (size_t i = 0; i < codec_stats.reference_count; i++)
            printf("CodecOPSD: reference %zu keeps %zu of %zu\n",
                   codec_stats.references[i].reference_index + 1,
                   codec_stats.references[i].dit_kept,
                   codec_stats.references[i].dit_total);
    }
    if (!result) {
        fprintf(stderr, "h3_generate failed: %s\n", h3_last_error(ctx));
        h3_free(ctx);
        return 1;
    }
    printf("Done in %.1fs\n", now() - g_start);
    printf("Result: %d frames @ %dfps, seed=%llu\n", result->frames, result->fps,
           (unsigned long long)result->seed);
    printf("Attention: %llu ccv calls (%llu direct)\n",
           (unsigned long long)result->ccv_attention_calls,
           (unsigned long long)result->ccv_attention_direct_calls);
    printf("Frames delivered via on_frame: %d, previews: %d\n", g_frames_received,
           g_previews_received);
    if (getenv("H3_ATTENTION_BACKEND"))
        printf("ccv attention dispatch count: %llu\n",
               (unsigned long long)h3_gpu_ccv_attention_dispatch_count());
    printf("Output written to: %s\n", output_path);
    h3_result_free(result);
    if (g_dump) fclose(g_dump);
    h3_free(ctx);
    return 0;
}
