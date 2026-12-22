/* SPDX-License-Identifier: GPL-3.0-only */
/* Local's loader against a whole simulated flash: the real package file list,
 * the real sample file, refusals, interruptions and the untouched store. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
static uint8_t device[0x100000], before[0x100000], *package; static uint32_t package_size;
static unsigned erases, programs, reads; static int stop_after=-1, damage;
static int ota_read(uint32_t off,uint8_t *p,uint32_t n)
{
    reads++;
    if(stop_after>=0 && !stop_after--) { stop_after=0; return -1; }
    if(off==0xF0000000u) return 0;
    assert(off+n<=package_size && n<=512);
    memcpy(p,package+off,n);
    if(damage && off>0xA0000u) { p[7]^=4; }
    return 0;
}
static int ldr_fread(uint32_t off,void *p,uint32_t n) { assert(off+n<=sizeof device); memcpy(p,device+off,n); return 0; }
static int range(uint32_t off,uint32_t n)
{
    return (off>=0x4000u && off+n<=0x97000u) || (off>=0xB1000u && off+n<=0xDE000u) || (off>=0xE0000u && off+n<=0xE5000u);
}
static int ldr_erase(uint32_t off) { assert(!(off&4095) && range(off,4096)); memset(device+off,255,4096); erases++; return 0; }
static int ldr_prog(uint32_t off,const void *p,uint32_t n)
{
    assert(range(off,n) && (off&255)+n<=256);
    for(uint32_t i=0;i<n;i++) device[off+i]&=((const uint8_t *)p)[i];
    programs++; return 0;
}
static void ldr_record_clear(void) {}
static int ldr_flash_known(void) { return 1; }
static void ldr_progress(uint32_t a,uint32_t b) { (void)a; (void)b; }
static uint32_t ota_rd16(const uint8_t *p) { return p[0]|(uint32_t)p[1]<<8; }
static uint32_t ota_rd32(const uint8_t *p) { return ota_rd16(p)|ota_rd16(p+2)<<16; }
static int ota_memeq(const uint8_t *a,const uint8_t *b,uint32_t n) { return !memcmp(a,b,n); }
static uint32_t ota_crc16(const uint8_t *p,uint32_t n,uint32_t c)
{
    while(n--) { c^=(uint32_t)*p++<<8; for(int i=0;i<8;i++) c=c&0x8000u?(c<<1)^0x1021u:c<<1; c&=0xffffu; }
    return c;
}
static void ota_jl_enc(uint8_t *p,uint32_t n)
{
    uint32_t k=0xffffu;
    while(n--) { *p++^=(uint8_t)k; k=((k<<1)^(k&0x8000u?0x1021u:0u))&0xffffu; }
}
static int ota_ufw(uint8_t *hdr,uint32_t *fl,uint32_t *fn,uint32_t *oo,uint32_t *on,uint32_t *crc)
{
    if(ota_read(0,hdr,512) || ota_read(512,hdr+512,512)) return -1;
    ota_jl_enc(hdr,0x40); *oo=*on=0;
    for(unsigned i=0;i<ota_rd16(hdr+8);i++) {
        uint8_t *e=hdr+0x40+i*0x50; ota_jl_enc(e,0x50);
        if(!ota_rd16(e)) { *crc=ota_rd16(e+4); *fl=ota_rd32(e+8); *fn=ota_rd32(e+12); }
    }
    return 0;
}
#include "../firmware/loader/ldr_core.c"
static const uint8_t *samples;
static int installed(void) { return !memcmp(device+0x93000,samples,0x4000) && !memcmp(device+0xB1000,samples+0x4000,0x2D000); }
static void kept(void)
{
    assert(!memcmp(device,before,0x4000) && !memcmp(device+0x97000,before+0x97000,0x1A000));
    assert(!memcmp(device+0xDE000,before+0xDE000,0x2000) && !memcmp(device+0xE5000,before+0xE5000,0x1B000));
}
static void fresh(void)
{
    for(unsigned i=0;i<sizeof device;i++) device[i]=(uint8_t)(i*31+(i>>9));
    memset(device+0x93000,255,0x4000); memset(device+0xB1000,255,0x2D000); memset(device+0xE0000,255,0x5000);
    /* the head of the package is the head of this chip */
    uint8_t hdr[1024]; uint32_t fl,n,a,b,c; assert(!ota_ufw(hdr,&fl,&n,&a,&b,&c)); memcpy(device,package+fl,0x4000);
    memcpy(before,device,sizeof device); erases=programs=reads=0;
}
int main(int argc,char **argv)
{
    assert(argc==3);
    FILE *f=fopen(argv[1],"rb"); assert(f); fseek(f,0,SEEK_END); package_size=ftell(f); rewind(f);
    package=malloc(package_size); assert(fread(package,1,package_size,f)==package_size); fclose(f);
    samples=package+strtoul(argv[2],0,0);
    fresh(); assert(!ldr_session() && installed()); kept(); unsigned first=reads;
    /* Again: nothing is read beyond the file's name, nothing erased. */
    erases=0; reads=0; assert(!ldr_session() && installed() && !erases && reads<first-380); kept();
    /* An older set is replaced. */
    device[0xB4321]^=9; assert(!ldr_session() && installed()); kept();
    /* Foreign data is left alone and the firmware is installed all the same. */
    fresh(); device[0x95123]=0x12; memcpy(before,device,sizeof device);
    assert(!ldr_session() && !memcmp(device+0x93000,before+0x93000,0x4000) && !memcmp(device+0xB1000,before+0xB1000,0x2D000)); kept();
    /* The cable pulled anywhere in the samples: no name, then a second go completes it. */
    for(unsigned cut=first-380;cut<first-4;cut+=41) {
        fresh(); stop_after=cut; (void)ldr_session(); stop_after=-1;
        assert(memcmp(device+0xDDFF0,"SGAM",4)); kept();
        assert(!ldr_session() && installed()); kept();
    }
    /* Samples damaged on the way twice: the firmware is there, the set has no name. */
    fresh(); damage=1; assert(!ldr_session()); damage=0;
    assert(!memcmp(device+0xDDFF0,"SGAW",4)); kept();
    assert(!ldr_session() && installed()); kept();
    puts("Local loader: samples written, kept, replaced, resumed and refused; store untouched");
}
