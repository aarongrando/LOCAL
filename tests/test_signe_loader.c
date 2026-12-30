/* SPDX-License-Identifier: GPL-3.0-only */
/* The real LOCAL update transaction against a whole simulated FM-1.
 * No device access. Fake only the flash hardware and the host transport. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <setjmp.h>
#include "../firmware/product.h"
#include "../firmware/loader/ldr_local_map.h"
#define FL_IN(off,n,lo,hi) ((off)>=(lo) && (off)<=(hi) && (n)<=(hi)-(off))
static uint8_t device[0x100000], before[0x100000], *package;
static uint8_t *preserved;
static uint32_t package_size, media, writes, app_writes, sound_writes, success, cleared, flash_bad;
static uint32_t fault_read, fault_prog, bad_transfer, transfer_hit, disconnect_at, transport, wrong_readback;
static uint32_t first_app, last_app, end_media, cut, refused_finish, corrupt_late;
static unsigned partial_at, partial_n, media_erases, allowed_erase;
static unsigned torn_erase, erase_first, erase_count, ignore_unmount, cut_unmount;
static unsigned change_media_after_preflight, corrupt_first_transfer;
static int mount_ok(void);
static jmp_buf lost_power;
static int installed(void)
{
    const uint8_t *bank = preserved ? preserved : package+media;
    return !memcmp(device+LL_A, bank, LL_SPLIT) &&
           !memcmp(device+LL_B, bank+LL_SPLIT, LL_SONGS-LL_B);
}
static int app_installed(void)
{
    return !memcmp(device+0x4000, package+0x4400, 0x93000-0x4000);
}
static int ota_read(uint32_t off, uint8_t *p, uint32_t n)
{
    if (++transport == disconnect_at) return -1;
    if (off == 0xF0000000u) {
        assert(installed() && app_installed());
        if (refused_finish) return -1;
        success++;
        return 0;
    }
    assert(n <= 512 && off <= package_size && n <= package_size-off);
    memcpy(p, package+off, n);
    if (off == bad_transfer && ++transfer_hit == (corrupt_first_transfer ? 1u : 2u)) p[7] ^= 4;
    return 0;
}
static int ldr_fread(uint32_t off, void *p, uint32_t n)
{
    assert(off <= sizeof device && n <= sizeof device-off);
    if (off == fault_read) return -1;
    if (off == LL_A && n == LL_SECTOR && change_media_after_preflight && !--change_media_after_preflight)
        device[off] = package[media];
    memcpy(p, device+off, n);
    if (sound_writes && off == wrong_readback) ((uint8_t *)p)[0] ^= 1;
    return 0;
}
static void changed(uint32_t off)
{
    ++writes;
    if (off < LL_A) {
        if (!app_writes++) first_app = writes;
        last_app = writes;
        /* A reset can see either a missing mount header or the complete
         * new app. No third choice, including while publishing 0x4000. */
        assert(!mount_ok() || (app_installed() && installed()));
        assert((device[LL_INTENT] == LL_STARTED || device[LL_INTENT] == LL_MIGRATING) && device[LL_RECORD+6] == 0x41);
        if (writes == first_app) assert((installed() || device[LL_INTENT]==LL_MIGRATING) &&
                                       (off == 0x4000 || device[0x4000]==255));
        if (corrupt_late && off == 0x6000) { device[LL_B+1] ^= 1; corrupt_late=0; }
    } else if (off < LL_SONGS) {
        if (device[LL_INTENT]==LL_MIGRATING) assert(!mount_ok());
        else assert(!app_writes);
        end_media = writes;
        ++sound_writes;
    }
    if (cut == writes) longjmp(lost_power, 1);
}
static int ldr_erase(uint32_t off)
{
    assert(!(off&4095u) && LDR_LOCAL_WRITE_OK(off,4096u));
    assert(off != 0x93000u);
    if (off >= LL_A && off < LL_SONGS) { assert(off == allowed_erase || device[LL_INTENT]==LL_MIGRATING); ++media_erases; }
    else assert(off < LL_A || off == 0xE4000);
    if (off == fault_prog) return -1;
    if (off == 0x4000) assert(!mount_ok());
    if (off == torn_erase) {
        assert(erase_first+erase_count <= 4096);
        memset(device+off+erase_first, 255, erase_count);
        longjmp(lost_power, 1);
    }
    memset(device+off, 255, 4096);
    changed(off);
    return 0;
}
static int ldr_prog(uint32_t off, const void *p, uint32_t n)
{
    assert(LDR_LOCAL_WRITE_OK(off,n) && n && (off&255)+n<=256);
    assert(!preserved || off < LL_A || off >= LL_A+LL_PAGE+64);
    if (off == fault_prog) return -1;
    int unmount = off == 0x4000 && n == 32 && !memcmp(p, (uint8_t[32]){0}, 32);
    if (unmount && ignore_unmount) return 0;
    for (uint32_t i=0; i<n; i++) {
        if (off == partial_at && i == partial_n && unmount == (int)cut_unmount) longjmp(lost_power, 1);
        if (!unmount && (off < LL_A || off >= LL_SONGS)) assert(device[off+i] == 255);
        uint8_t want = ((const uint8_t *)p)[i];
        assert((device[off+i] & want) == want);
        device[off+i] &= want;
    }
    changed(off);
    return 0;
}
static void ldr_record_clear(void) { ++cleared; }
static int ldr_flash_known(void) { return !flash_bad; }
static void ldr_progress(uint32_t done, uint32_t total) { assert(done <= total); }
#include "loader-wire.h"
#include "../firmware/loader/ldr_core.c"
static int mount_ok(void)
{
    uint8_t h[32];
    uint32_t key;
    memcpy(h,device+LDR_APP_LO,sizeof h);
    if (ll_blank(h,sizeof h)) return 0;
    assert(!ldr_chip_key(&key));
    ldr_sfc(h,sizeof h,0,key);
    return ota_crc16(h+2,30,0)==ota_rd16(h);
}
static void kept(void)
{
    assert(!memcmp(device,before,0x4000));
#ifdef LOCAL_RETURN_9386
    if (preserved) assert(!memcmp(device+LL_A, before+LL_A, LL_PAGE+LL_GAP));
#else
    assert(!memcmp(device+0x93000,before+0x93000,LL_SECTOR));
#endif
    assert(!memcmp(device+0x97000,before+0x97000,0x1A000));
    assert(!memcmp(device+LL_SONGS,before+LL_SONGS,0x2000));
    assert(!memcmp(device+0xE5000,before+0xE5000,0x1B000));
}
static void reset_faults(void)
{
    fault_read = fault_prog = bad_transfer = wrong_readback = UINT32_MAX;
    writes = app_writes = sound_writes = success = cleared = flash_bad = 0;
    transfer_hit = disconnect_at = transport = cut = refused_finish = corrupt_late = 0;
    allowed_erase = media_erases = partial_at = partial_n = 0;
    first_app = last_app = end_media = 0;
    torn_erase = erase_first = erase_count = ignore_unmount = cut_unmount = 0;
    change_media_after_preflight = corrupt_first_transfer = 0;
}
static void put_record(unsigned at)
{
    uint8_t *r = device+at;
    memset(r,0,80);
    ota_wr16(r+2,0x5A0D); ota_wr16(r+4,0x5A01); ota_wr16(r+6,0x5441);
    memcpy(r+8,"ota-FM-1_015",12);
    ota_wr32(r+72,LL_STAGE);
    ota_wr16(r,ota_crc16(r+2,78,0));
}
static void stage(void)
{
    uint8_t hdr[1024]; uint32_t fl, len, off, n, crc;
    reset_faults();
    assert(!ota_ufw(hdr,&fl,&len,&off,&n,&crc) && len == LDR_APP_HI && n >= 512 && n <= 0x4E20);
    assert(!stage_loader(hdr,package+off));
    memset(device+LL_STAGE,255,0x5000);
    uint8_t *h = device+LL_STAGE;
    memcpy(h+32,package+off+32,n-32);
    memset(h,0,32); ota_wr16(h+2,0xFFFF);
    ota_wr32(h+4,LL_STAGE); ota_wr32(h+8,n); h[12]=0x41; h[13]=255;
    ota_wr16(h+14,0xFFFF); memcpy(h+16,"LOADER.BIN",10); ota_wr16(h,ota_crc16(h+2,30,0));
    put_record(LL_RECORD);
    memcpy(before,device,sizeof device);
    reset_faults();
}
static void fresh(void)
{
    for (unsigned i=0; i<sizeof device; i++) device[i]=(uint8_t)(i*31+(i>>9));
    /* A valid old header and a different body, including its first sector. */
    memcpy(device,package+0x400,0x4020);
    memset(device+LL_A,255,LL_SPLIT); memset(device+LL_B,255,LL_STAGE-LL_B);
    if (preserved) memcpy(device+LL_A,preserved,LL_PAGE);
    /* A valid-looking record in a JamesOS slot must never be scanned or erased. */
    put_record(0x98F00);
    uint8_t *song=device+LL_SONGS;
    memset(song,0,SG_ENTRY);
    ota_wr32(song,SG_MAGIC); ota_wr32(song+4,SG_SINGLE); ota_wr32(song+8,42);
    ota_wr32(song+12,ll_crc(0,song,SG_ENTRY-4)); ota_wr32(song+SG_ENTRY-4,SG_DONE);
    stage();
    assert(mount_ok() && !app_installed());
}
static void complete(void)
{
    assert(!ldr_session() && success==1 && cleared==1 && installed() && app_installed());
    assert(mount_ok());
    assert(ll_blank(device+LL_RECORD,80)); kept();
}
static void refuse(void)
{
    memcpy(before,device,sizeof device);
    assert(ldr_session()==LDR_LOCAL_REFUSED && !success && !app_writes && cleared==1);
    assert(!memcmp(device,before,LL_STAGE) && ll_blank(device+LL_RECORD,80)); kept();
}
static void interrupted(uint32_t at)
{
    fresh(); cut=at;
    if (!setjmp(lost_power)) { (void)ldr_session(); assert(0); }
    kept();
    assert(!success && !cleared);
    if (device[LL_INTENT]==255) {
        assert(!memcmp(before,device,LL_A));
        /* The previous application may clear an abandoned stage on boot. */
        stage();
    } else {
        assert(device[LL_RECORD+6] == 0x41 && installed());
        reset_faults();
        /* A bad file on resume must not jump into a partially written app. */
        package[media+17]^=1;
        assert(ldr_session()==LL_RETRY && !cleared && !success && !writes);
        package[media+17]^=1;
        reset_faults();
    }
    complete();
}
static void torn(uint32_t at, uint32_t bytes)
{
    fresh(); partial_at = at; partial_n = bytes;
    if (!setjmp(lost_power)) { (void)ldr_session(); assert(0); }
    kept(); assert(!success && !cleared);
    if (at >= LL_A) {
        assert(!memcmp(device,before,LL_A));
        stage();
    } else {
        assert(installed() && device[LL_INTENT] == LL_STARTED);
        if (at == 0x4020) assert(ll_blank(device+0x4000,32));
        if (at == 0x4000) assert(!memcmp(device+0x4020,package+0x4420,LDR_APP_HI-0x4020));
        reset_faults();
    }
    complete();
}
static void torn_sector(unsigned addr, unsigned first, unsigned count)
{
    torn_erase=addr; erase_first=first; erase_count=count;
    if (!setjmp(lost_power)) { (void)ldr_session(); assert(0); }
    kept(); assert(!success && !cleared && device[LL_RECORD+6]==0x41);
    if (addr==LDR_APP_LO) {
        assert(!mount_ok() && device[LL_INTENT]==LL_STARTED && installed());
        reset_faults();
    } else {
        assert(!memcmp(device,before,LL_A) && mount_ok());
        stage(); allowed_erase=addr;
    }
    complete();
}
static void erase_cuts(void)
{
    /* The old header would survive a body-only erase without unmount. */
    fresh(); torn_sector(LDR_APP_LO,32,LL_SECTOR-32);
    fresh(); torn_sector(LDR_APP_LO,0,16);
    fresh(); ignore_unmount=1;
    assert(ldr_session()==LL_RETRY && !cleared && !success && !app_writes && mount_ok());
    assert(!memcmp(device,before,LL_A)); kept();
    reset_faults(); complete();
    fresh(); cut_unmount=1; partial_at=LDR_APP_LO; partial_n=8;
    if (!setjmp(lost_power)) { (void)ldr_session(); assert(0); }
    kept(); assert(!success && !cleared && !memcmp(device+0x4020,before+0x4020,LL_A-0x4020));
    reset_faults(); complete();
    /* Reproduce partial erasure on both sides of the JamesOS slots.
     * The damaged bit survives one cut, disappears in the next. */
    for (unsigned i=0; i<2; ++i) {
        unsigned addr=i ? LL_B : LL_A;
        for (unsigned j=0; j<2; ++j) {
            fresh(); memcpy(device+LL_A,package+media,LL_SPLIT);
            memcpy(device+LL_B,package+media+LL_SPLIT,LL_SONGS-LL_B);
            unsigned a=addr; while (!device[a]) ++a;
            assert(a<addr+64); device[a]&=device[a]-1;
            stage(); allowed_erase=addr;
            torn_sector(addr,j ? 0 : 101,2039);
        }
    }
    fresh(); memcpy(device+SG_AMB_TAIL,"SGAW",4); memset(device+SG_AMB_TAIL+4,0,12);
    stage(); allowed_erase=LL_SONGS-LL_SECTOR; torn_sector(allowed_erase,0,LL_SECTOR-10);
}
static void invalid_entry(unsigned entry, unsigned field, uint32_t value)
{
    uint8_t saved[1024];
    memcpy(saved,package,sizeof saved);
    fresh();
    ota_jl_enc(package,0x40);
    uint8_t *e=package+0x40+entry*0x50;
    ota_jl_enc(e,0x50); ota_wr32(e+field,value); ota_jl_enc(e,0x50);
    ota_wr16(package+2,ota_crc16(package+0x40,LL_FILES*0x50,0));
    ota_wr16(package,ota_crc16(package+2,0x3E,0)); ota_jl_enc(package,0x40);
    refuse();
    memcpy(package,saved,sizeof saved);
}
/* Use actual bank bytes for both previous layouts. A 906 install over
 * an earlier LOCAL leaves that entire first sector in place. A 907
 * return also covers a unit originally installed on empty space. */
static uint8_t old[SG_AMB_BYTES], reserved[SG_AMB_BYTES], split[SG_AMB_BYTES];
static uint8_t prior_app[LDR_APP_HI];
static void read_fixture(const char *name, uint8_t *data, size_t length)
{
    FILE *f=fopen(name,"rb");
    assert(f && fread(data,1,length,f)==length && fgetc(f)==EOF && !fclose(f));
}
static void previous(unsigned mode)
{
    preserved = NULL;
    fresh();
    if (prior_app[0] || prior_app[1]) memcpy(device,prior_app,sizeof prior_app);
    const uint8_t *original = (mode & 1u) ? reserved : old;
#ifdef LOCAL_RETURN_9386
    if (mode & 1u) preserved=reserved;
    memcpy(device+0x93000,original,mode>1 ? (mode&1u ? LL_PAGE : 0) : LL_SECTOR);
    original=split;
#else
    memcpy(device+0x93000,original,LL_SECTOR);
#endif
    memcpy(device+LL_SHARED,original+LL_SECTOR,0x3000);
    memcpy(device+LL_B,original+0x4000,LL_SONGS-LL_B);
    stage();
    assert(mount_ok() && !app_installed() && !installed());
}
static void resume_migration(void)
{
    assert(device[LL_INTENT]==LL_MIGRATING && !success && !cleared);
    kept();
    if (mount_ok()) assert((app_installed() && installed()) || !memcmp(before,device,LL_STAGE));
    reset_faults();
    package[media+17]^=1;
    assert(ldr_session()==LL_RETRY && !success && !cleared && !writes);
    package[media+17]^=1;
    reset_faults();
    complete();
}
static void cut_migration(unsigned mode, unsigned at)
{
    previous(mode); cut=at;
    if (!setjmp(lost_power)) { (void)ldr_session(); assert(0); }
    resume_migration();
}
static void migrations(unsigned mode)
{
    previous(mode); complete();
    assert(media_erases && first_app<end_media && end_media<last_app);
    unsigned last=last_app, sounds=end_media, erases=media_erases;
    stage(); complete(); assert(!app_writes && !sound_writes);
    /* With or without the settings signature, all shared sectors must
     * agree. One alien byte and even an intact directory are insufficient. */
    previous(mode); device[LL_B+113]^=1; refuse();
    previous(mode); device[LL_SHARED+14]^=1; refuse();
    previous(mode); device[LL_SONGS+20]^=1; refuse();
    previous(mode); device[0x93000+0x390]=0x55; device[0x93000+0x391]=0x91; refuse();
    previous(mode); device[LL_INTENT]=LL_STARTED;
    assert(ldr_session()==LL_RETRY && !writes && !cleared && mount_ok());
    previous(mode); fault_prog=LL_INTENT;
    assert(ldr_session()==LL_RETRY && !writes && !cleared && mount_ok());
    previous(mode); ignore_unmount=1;
    assert(ldr_session()==LL_RETRY && !sound_writes && !app_writes && mount_ok());
    resume_migration();
    previous(mode); bad_transfer=media+LL_SPLIT; corrupt_first_transfer=1; refuse();
    previous(mode); fault_prog=LL_SHARED; assert(ldr_session()==LL_RETRY && !mount_ok());
    resume_migration();
    /* Fail closed even with intent if the suffix no longer matches. */
    previous(mode); fault_prog=LL_SHARED; assert(ldr_session()==LL_RETRY);
    device[LL_B+777]^=1;
    reset_faults(); assert(ldr_session()==LL_RETRY && !writes && !cleared);
    device[LL_B+777]^=1; reset_faults(); complete();
    previous(mode); refused_finish=1;
    assert(ldr_session()==LDR_ENOFIN && !success && !cleared && installed() && app_installed());
    reset_faults(); complete(); assert(!app_writes && !sound_writes);
    /* Cut in the middle of sector erase and page programming, on both
     * sides of projects. Retry with the exact same updater and file. */
    unsigned points[]={LL_SHARED,LL_SHARED+2*LL_SECTOR,0xbd000u,LL_SONGS-LL_SECTOR};
    for (unsigned i=0; i<sizeof points/sizeof points[0]; i++) {
        previous(mode);
        torn_erase=points[i]; erase_first=125; erase_count=2451;
        if (!setjmp(lost_power)) { (void)ldr_session(); assert(0); }
        assert(!mount_ok()); resume_migration();
        previous(mode);
        partial_at=points[i]; partial_n=67;
        if (!setjmp(lost_power)) { (void)ldr_session(); assert(0); }
        assert(!mount_ok()); resume_migration();
    }
#ifdef LOCAL_RETURN_9386
    if (mode>1) {
        previous(mode); partial_at=0x93000u+(preserved ? LL_PAGE+LL_GAP : 0); partial_n=93;
        if (!setjmp(lost_power)) { (void)ldr_session(); assert(0); }
        resume_migration();
    }
#endif
    unsigned cuts[]={1,2,3,4,5,16,48,65,sounds-1,sounds,sounds+1,last-17,last-16,last-1,last};
    for (unsigned i=0; i<sizeof cuts/sizeof *cuts; i++) cut_migration(mode,cuts[i]);
    if (getenv("LOCAL_EVERY_CUT") || getenv("LOCAL_MIGRATION_CUTS")) {
        for (unsigned i=1; i<=last; ++i) {
            cut_migration(mode,i);
            if (!(i%256)) { printf("Migration %u: resumed %u/%u\n",mode,i,last); fflush(stdout); }
        }
        printf("Retried every one of %u simulated migration mutations\n",last);
    }
    printf("PASS: %s migration %u, %u changed sectors, protected stores intact, mount last, retry safe\n",
           BR_PRODUCT_LOADER_IDENTITY,mode,erases);
    preserved=NULL;
}
#ifndef LOCAL_RETURN_9386
/* Stock M-Flasher writes the program, then erases each run before
 * programming it. Exercise the handoff from a mixed bank to 906. */
static void stock_cut(unsigned mode, unsigned step)
{
    previous(mode);
    memcpy(device+LDR_APP_LO,package+0x400+LDR_APP_LO,LDR_APP_HI-LDR_APP_LO);
    if (step==1) memset(device+LL_A+2048,255,2048);
    if (step==2 || step==3) memset(device+LL_A,255,LL_SPLIT);
    if (step==3) memcpy(device+LL_A,package+media,6144);
    if (step>=4) memcpy(device+LL_A,package+media,LL_SPLIT);
    if (step==5) memset(device+LL_B+0xa800,255,2048);
    if (step>=6) memset(device+LL_B,255,LL_SONGS-LL_B);
    if (step==7) memcpy(device+LL_B,package+media+LL_SPLIT,0x20800);
    stage();
    assert(app_installed() && !installed());
}
static void stock_repair(unsigned mode)
{
    for (unsigned step=0; step<8; ++step) {
        stock_cut(mode,step); complete();
        stock_cut(mode,step);
        device[0xd1027]=0x21; device[0xd1028]=0x34; refuse();
        stock_cut(mode,step); cut=7;
        if (!setjmp(lost_power)) { (void)ldr_session(); assert(0); }
        resume_migration();
    }
    /* A mix is untrusted if even a single byte of the new app differs. */
    stock_cut(mode,4); device[0x9500]^=1; refuse();
    printf("PASS: 906 recovered eight interrupted stock installs on layout %u, refused foreign data\n",mode);
}
#endif
int main(int argc,char **argv)
{
    assert(argc==6 || argc==7);
    read_fixture(argv[3],old,sizeof old);
    read_fixture(argv[4],reserved,sizeof reserved);
    read_fixture(argv[5],split,sizeof split);
    if (argc==7) read_fixture(argv[6],prior_app,sizeof prior_app);
    FILE *f=fopen(argv[1],"rb"); assert(f); fseek(f,0,SEEK_END); package_size=ftell(f); rewind(f);
    package=malloc(package_size); assert(fread(package,1,package_size,f)==package_size); fclose(f);
    media=(uint32_t)strtoul(argv[2],0,0); assert(media+LL_BYTES==package_size);
    /* A 905 update offered by an old browser tab must not start even
     * though it has the same generic staging signature as 907. */
    uint8_t h[1024]={0}, b[512]={0};
    ota_wr16(h+8,3); ota_wr16(h+0xe0,101);
    memcpy(b+0x4a,"FELUCCA-LOADER-1",16);
    assert(stage_loader(h,b)==-7);
    ota_wr16(h+8,2); assert(!stage_loader(h,b));
    assert(!LDR_LOCAL_WRITE_OK(0x97000u,1u) && !LDR_LOCAL_WRITE_OK(0xB0FFFu,2u));
    assert(!LDR_LOCAL_WRITE_OK(0xDE000u,1u) && !LDR_LOCAL_WRITE_OK(0xFC000u,1u));
#ifdef LOCAL_RETURN_9386
    fresh(); refuse();
    /* 9386 would not start over this, so do not go back to it. */
    previous(0); memset(device+LL_SONGS,0x21,0x2000); stage(); refuse();
    for (unsigned i=0; i<4; ++i) migrations(i);
    previous(3); memset(device+LL_A+4,255,LL_PAGE-4); refuse();
    previous(3); device[LL_A+LL_PAGE+7]=0; refuse();
    previous(3); device[LL_A+LL_PAGE-1]=0; refuse();
#else
    assert(!LDR_LOCAL_WRITE_OK(0x93000u,1u) && !LDR_LOCAL_WRITE_OK(0x92fffu,2u));
    fresh(); complete(); assert(first_app==end_media+2 && last_app==writes-1);
    unsigned first=first_app, last=last_app, sounds=end_media, transfers=transport;
    printf("LOCAL loader: %u writes through mount, %u media pages, %u requests\n",last,sounds,transfers);
    stage(); complete(); assert(!app_writes && !sound_writes);
    /* Neither a tag nor a matching prefix authorizes clearing unknown data. */
    fresh(); device[0x95123]=0x12; refuse();
    fresh(); device[0xB5012]=0x15; memcpy(device+SG_AMB_TAIL,package+package_size-16,16); refuse();
    fresh(); memcpy(device+SG_AMB_TAIL,"SGAW",4); refuse();
    fresh(); device[LL_SONGS+SG_ENTRY+11]=9; refuse();
    fresh(); device[LL_SONGS+30]=9; refuse();
    fresh(); device[LL_SONGS+SG_ENTRY-1]^=1; refuse();
    fresh(); device[LL_SONGS+SG_ENTRY-4]^=1; stage(); complete();
    fresh(); fault_read=LL_SONGS; refuse();
    /* Pages that never held a LOCAL song do not block it, and stay put. */
    for (unsigned pass=0; pass<4; ++pass) {
        fresh();
        uint8_t *area=device+LL_SONGS;
        memset(area,pass==3 ? 0 : 255,0x2000);
        if (pass==0) for (unsigned i=0;i<0x2000;++i) area[i]=(uint8_t)(i*37+(i>>5));
        if (pass==1) area[5000]=0x20;
        if (pass==2) memcpy(area+4096,"\x55\xaa\xaa\x55\x91\x6a",6);
        stage(); complete();
        assert(!memcmp(area,before+LL_SONGS,0x2000));
        stage(); fault_read=LL_SONGS+7*SG_ENTRY; refuse();
        /* A trace of a song in any page, at either end, still refuses. */
        for (unsigned i=0;i<16;++i) {
            fresh(); memset(area,pass==3 ? 0 : 0x21,0x2000);
            ota_wr32(area+(i/2)*SG_ENTRY+(i&1 ? SG_ENTRY-4 : 0),
                     !(i&1) ? SG_MAGIC : pass==0 ? SG_DONE : pass==1 ? SG_ARMED : SG_SPENT);
            stage(); refuse();
        }
    }
    puts("PASS: other data in the song area installs unchanged, any trace of a song refuses");
    /* A cleanly torn SGN1 header is recoverable. Its bytes stay put.
     * A coincidental prefix followed by foreign data must not pass. */
    for (unsigned n=1; n<8; ++n) {
        fresh(); memcpy(device+LL_SONGS+SG_ENTRY,device+LL_SONGS,n);
        stage(); complete();
    }
    fresh(); device[LL_SONGS+SG_ENTRY]='S'; device[LL_SONGS+SG_ENTRY*2-1]=0; refuse();
    fresh(); memset(device+LL_SONGS+SG_ENTRY-4,255,4); stage(); complete();
    /* Only a verified complete group with explicit erase authority
     * permits an interrupted opposite-sector erase. Never touch it. */
    for(unsigned pass=0;pass<6;pass++) {
        fresh();
        uint8_t *song=device+LL_SONGS;
        ota_wr32(song+SG_ENTRY-4,pass==1 ? SG_SPENT : pass==2 ? 0x454e4f00u : SG_ARMED);
        memset(song+4*SG_ENTRY,19,631);
        if(pass==3) song[21]^=1;
        if(pass==4) song[SG_ENTRY+31]^=1;
        if(pass==5) {
            ota_wr32(song+4,SG_FOUR);
            ota_wr32(song+12,0);
            ota_wr32(song+12,ll_crc(0,song,SG_ENTRY-4));
        }
        stage();
        if(!pass) complete(); else refuse();
    }
    fresh(); memcpy(device+LL_A,package+media,4096);
    memcpy(device+SG_AMB_TAIL,"SGAW",4); memset(device+SG_AMB_TAIL+4,0,12);
    stage(); allowed_erase=0xDD000; complete(); assert(media_erases==1);
    /* One-bit changes may need one erase or just a NOR write. Two
     * unknown dirty bits are not the same proof and must not be cleared. */
    fresh(); memcpy(device+LL_A,package+media,LL_SPLIT);
    memcpy(device+LL_B,package+media+LL_SPLIT,LL_SONGS-LL_B);
    unsigned pos=LL_B; while (device[pos]!=0xff && !(device[pos]&1)) ++pos;
    assert(pos<LL_SONGS); device[pos]^=1; stage(); allowed_erase=pos&~4095u;
    complete(); assert(media_erases==1);
    device[pos]^=1; unsigned p2=pos+1; while (!device[p2]) ++p2;
    device[p2]&=device[p2]-1; stage(); refuse();
    for (unsigned n=1;n<=32;n++) torn(LL_A,n);
    torn(LL_A,127); torn(LL_A+LL_PAGE,1); torn(LL_B,179);
    fresh(); device[LL_A+1]=package[media+1]; refuse();
    fresh(); device[LL_A]=package[media]|1u; refuse();
    fresh(); device[LL_A]=package[media]; device[LL_B]=package[media+LL_SPLIT]; refuse();
    fresh(); change_media_after_preflight=2;
    assert(ldr_session()==LDR_LOCAL_REFUSED && !sound_writes && !app_writes); kept();
    erase_cuts();
    torn(0x6000,33); torn(0x4020,111); torn(0x4000,16);
    fresh(); device[LL_STAGE+36]^=1; refuse();
    fresh(); device[LL_RECORD]^=1; assert(ldr_session()==LL_RETRY && !writes);
    fresh(); flash_bad=1; assert(ldr_session()==LL_RETRY && !writes);
    invalid_entry(2,0,100); invalid_entry(2,12,LL_SPLIT-1);
    invalid_entry(2,20,0x93000); invalid_entry(3,20,0xb0000); invalid_entry(3,0,100);
    invalid_entry(3,12,LL_BYTES); invalid_entry(3,8,media); invalid_entry(3,64,0);
    invalid_entry(2,8,0x400); invalid_entry(2,8,0xFFFFFD00u); invalid_entry(0,12,0x90000);
    fresh(); package[media+40]^=4; refuse(); package[media+40]^=4;
    fresh(); package[0x15037]^=4; refuse(); package[0x15037]^=4;
    fresh(); bad_transfer=media; refuse();
    fresh(); fault_read=0x90000; refuse();
    fresh(); fault_read=LL_B; refuse();
    fresh(); fault_prog=LL_A; refuse();
    fresh(); wrong_readback=LL_A; assert(ldr_session()==LDR_LOCAL_REFUSED && !success && !app_writes); kept();
    fresh(); corrupt_late=1; assert(ldr_session()==LL_RETRY && !success && !cleared && ll_blank(device+0x4000,256)); kept();
    fresh(); refused_finish=1; assert(ldr_session()==LDR_ENOFIN && !success && !cleared && app_installed() && installed());
    reset_faults(); complete();
    /* Cable before preflight, bank copy, body and final mount. */
    for (unsigned i=1; i<transfers; i+=197) {
        fresh(); disconnect_at=i;
        int rc=ldr_session(); kept(); assert(!success);
        if (rc==LDR_LOCAL_REFUSED) { assert(!app_writes && !memcmp(device,before,LL_A)); stage(); }
        else { assert(rc==LL_RETRY && !cleared && installed()); reset_faults(); }
        complete();
    }
    unsigned cuts[]={1,2,63,64,65,sounds-1,sounds,first-1,first,first+1,first+15,first+16,
                     first+17,first+32,first+68,first+127,first+801,last-17,last-16,last-1,last};
    for (unsigned i=0; i<sizeof cuts/sizeof cuts[0]; i++) interrupted(cuts[i]);
    if (getenv("LOCAL_EVERY_CUT") || getenv("LOCAL_ORIGINAL_CUTS")) {
        for (unsigned i=1; i<=last; ++i) {
            interrupted(i);
            if (!(i%256)) { printf("Resumed %u/%u\n", i, last); fflush(stdout); }
        }
        printf("Retried after each of %u simulated flash mutations\n",last);
    }
    migrations(0); migrations(1);
    stock_repair(0); stock_repair(1);
#endif
    free(package);
    puts("PASS: complete or refused, bounded repair, mount header last, torn writes recover, both song stores unchanged");
    return 0;
}
