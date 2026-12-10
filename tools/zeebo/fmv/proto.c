/* host prototype: SFD -> pl_mpeg video decode -> YUV420 + RGB565 dumps (+ video ES dump).
 * Same demux path as SA1 zplm.c (direct 0xE0 packets; the Sofdec system header only declares audio). */
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#define PL_MPEG_IMPLEMENTATION
#include PLM_HDR
static plm_demux_t *demux;
static FILE *esf;
static void feed_video(plm_buffer_t *vb, void *u){
  plm_packet_t *p;
  while((p=plm_demux_decode(demux))){
    if(p->type==PLM_DEMUX_PACKET_VIDEO_1){ plm_buffer_write(vb,p->data,p->length); if(esf)fwrite(p->data,1,p->length,esf); return; }
  }
  plm_buffer_signal_end(vb);
}
static unsigned short cv(int Y0,int cb,int cr){
  int Y=(Y0-16)*298; int r=(Y+409*cr+128)>>8, g=(Y-100*cb-208*cr+128)>>8, b=(Y+516*cb+128)>>8;
  r=r<0?0:r>255?255:r; g=g<0?0:g>255?255:g; b=b<0?0:b>255?255:b;
  return (unsigned short)(((r>>3)<<11)|((g>>2)<<5)|(b>>3));
}
int main(int argc,char**argv){
  FILE*f=fopen(argv[1],"rb"); int nf=atoi(argv[2]); const char*pre=argv[3];
  fseek(f,0,SEEK_END); long sz=ftell(f); fseek(f,0,SEEK_SET);
  unsigned char*m=malloc(sz); fread(m,1,sz,f); fclose(f);
  char fn[256]; sprintf(fn,"%s.es",pre); esf=fopen(fn,"wb"); /* before video create: it pulls packet 1 */
  plm_buffer_t*b=plm_buffer_create_with_memory(m,sz,0);
  demux=plm_demux_create(b,0);
  plm_buffer_t*vb=plm_buffer_create_with_capacity(256*1024);
  plm_buffer_set_load_callback(vb,feed_video,0);
  plm_video_t*v=plm_video_create_with_buffer(vb,1);
  sprintf(fn,"%s.yuv",pre); FILE*fy=fopen(fn,"wb");
  sprintf(fn,"%s.rgb565",pre); FILE*fr=fopen(fn,"wb");
  int n=0; plm_frame_t*fr_;
  while(n<nf && (fr_=plm_video_decode(v))){
    int w=fr_->width,h=fr_->height;
    for(int y=0;y<h;y++)fwrite(fr_->y.data+y*fr_->y.width,1,w,fy);
    for(int y=0;y<h/2;y++)fwrite(fr_->cb.data+y*fr_->cb.width,1,w/2,fy);
    for(int y=0;y<h/2;y++)fwrite(fr_->cr.data+y*fr_->cr.width,1,w/2,fy);
    for(int y=0;y<h;y++){ unsigned short row[1024];
      for(int x=0;x<w;x++) row[x]=cv(fr_->y.data[y*fr_->y.width+x],fr_->cb.data[(y>>1)*fr_->cb.width+(x>>1)]-128,fr_->cr.data[(y>>1)*fr_->cr.width+(x>>1)]-128);
      fwrite(row,2,w,fr);}
    if(n==0)fprintf(stderr,"size %dx%d fps %.3f\n",w,h,plm_video_get_framerate(v));
    n++;
  }
  fprintf(stderr,"decoded %d frames\n",n); fclose(fy);fclose(fr);fclose(esf); return 0; }
