#include "h3_private.h"
#include "h3_video_vae.h"
#include "h3_audio_vae.h"
#include "h3_av_writer.h"
#include "h3_host.h"
#include <math.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
static void stages(int done,int total,void *arg) {
    fprintf(stderr,"%s %d/%d\n",(const char *)arg,done,total);
}
int main(int argc,char **argv) {
    if(argc!=4)return 2;
    char err[512]={0}, vd[4096],ad[4096];
    if(snprintf(vd,sizeof(vd),"%s/FL2VA/video_vae/source",argv[1]) >= (int)sizeof(vd) ||
       snprintf(ad,sizeof(ad),"%s/FL2VA/audio_vae",argv[1]) >= (int)sizeof(ad))return 2;
    FILE *f=fopen(argv[2],"rb");
    int32_t h[9]={0};
    if(!f || fread(h,sizeof(h),1,f)!=1 || h[0]!=0x544c3348 ||
       h[1]!=1 || h[2]!=24 || h[6]!=32 || (h[8]!=124 && h[8]!=192) ||
       h[3]<=0 || h[3]>124 || h[4]<=0 || h[4]>100 ||
       h[5]<=0 || h[5]>100 || h[7]<=0 || h[7]>1000) {
        if(f)fclose(f);
        fprintf(stderr,"invalid H3LT frame count\n");return 3;
    }
    size_t vn=(size_t)24*h[3]*h[4]*h[5],an=(size_t)64*h[7];
    float *v=malloc(vn*sizeof(float)),*a=malloc(an*sizeof(float));
    h3_audio_waveform audio={0}; h3_video_frames frames={0}; uint8_t *rgb=NULL;
    int good=v&&a&&fread(v,sizeof(float),vn,f)==vn&&fread(a,sizeof(float),an,f)==an&&fgetc(f)==EOF;
    fclose(f);
    for(size_t i=0;good && i<vn;i++)if(!isfinite(v[i]))good=0;
    for(size_t i=0;good && i<an;i++)if(!isfinite(a[i]))good=0;
    if(good)good=h3_audio_vae_decode(ad,"h3_shaders.metal",a,h[7],stages,"audio", &audio,err,sizeof(err));
    free(a);
    if(good)good=h3_video_vae_decode(vd,"h3_shaders.metal",v,h[3],h[4],h[5],stages,"video",&frames,err,sizeof(err));
    free(v);
    if(good)good=frames.frames==h[8];
    if(good) {
        rgb=h3_rgb_f32_to_u8(frames.rgb,(size_t)frames.frames*frames.height*frames.width*3);
        good=!!rgb;
    }
    if(good&&(frames.width!=384||frames.height!=672)) {
        uint8_t *resized=NULL;
        good=h3_resize_rgb24_high_quality(rgb,frames.frames,frames.width,frames.height,384,672,&resized);
        free(rgb);rgb=resized;
    }
    if(good)good=h3_av_write_rgb24_f32(argv[3],rgb,h[8],384,672,24,audio.pcm,audio.samples,audio.channels,audio.sample_rate,0,0,err,sizeof(err));
    if(!good)fprintf(stderr,"decode failed: %s\n",err);
    free(rgb);h3_video_frames_free(&frames);h3_audio_waveform_free(&audio);
    return good?0:1;
}
