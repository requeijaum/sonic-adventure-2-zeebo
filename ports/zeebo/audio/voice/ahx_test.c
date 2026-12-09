/* ahx_test AFS idx_first idx_last out.raw  -> decodes clips [first,last] to concatenated s16le; prints per-clip lines "idx samples" */
#include "ahx_dec.h"
#include <stdio.h>
#include <stdlib.h>
static int rd(void *u, uint32_t off, uint8_t *b, int n){ FILE*f=u; if(fseek(f,off,SEEK_SET))return -1; return (int)fread(b,1,n,f);}
static afs_entry tab[4096];
int main(int c,char**v){
    FILE*f=fopen(v[1],"rb"); int a=atoi(v[2]),z=atoi(v[3]); FILE*o=fopen(v[4],"wb"); int n=afs_read_toc(rd,f,tab,4096);
    static ahx_stream s; int16_t buf[777]; int i,k;
    for(i=a;i<=z&&i<n;i++){ int tot=0; if(ahx_open(&s,rd,f,tab[i].off,tab[i].size)<0){printf("%d ERR\n",i);continue;}
        while((k=ahx_read(&s,buf,777))>0){fwrite(buf,2,k,o);tot+=k;} printf("%d %d %d\n",i,tot,s.err);}
#ifdef AHX_DBG
    { extern long long ahx_dbg_max; printf("MAXINTER %lld (%.1f%% of int32)\n",ahx_dbg_max,ahx_dbg_max*100.0/2147483647.0); }
#endif
    return 0;}
