/* SPDX-License-Identifier: GPL-3.0-only */
/* Play each place with its band and with the ambience alone, through the
 * instrument's own controls and audio path.
 * render <signe_ambience.bin> <output folder> [place] */
#define DINGHY_HOST 1
#define SIGNE_HOST 1
#define DINGHY_DEVICE_SAVE_TEST 1
#define main host_unused_main
#include "../../../firmware/src/dinghy.c"
#undef main
#include <assert.h>
static FILE *out[3];                            /* together, band, ambience */
static double power[3]; static unsigned count_; static int peak[3];
/* The band waits for a player: a two-bar phrase on the white keys, every sixth bar. */
static unsigned since,playing_;
static void hand(void)
{
    static const uint8_t white[]={0,2,4,6,7,9,11,12,14,16,18,19,21,23,24,26};
    static const struct { uint8_t at,key,len; } line[]={{0,7,2},{4,9,3},{10,8,3},{15,6,2},{20,7,5},{28,11,4}};
    if(!playing_ || !br_playing) { if(fm1_in.notes) fm1_in.notes=0; since=0; return; }
    unsigned step=since++*br_bpm/15000u%96u;
    uint32_t down=0;
    for(unsigned i=0;i<6;i++) if(step>=line[i].at && step<(unsigned)line[i].at+line[i].len) down=1u<<white[line[i].key];
    for(unsigned k=0;k<27;k++) if((down&~fm1_in.notes)>>k&1) host_note_tick[k]=host_ticks;
    host_note_pressed|=down&~fm1_in.notes;
    fm1_in.notes=down; host_note_stamped=down;
}
static void play_ms(unsigned ms)
{
    static uint32_t owed;
    while(ms--) {
        host_ticks=++fm1_ms*24000u;
        owed+=44100;
        while(owed>=256000) {
            owed-=256000;
            int32_t mix[512],dry[512];
            memset(mix,0,sizeof mix);
            /* Tap the same band once, then mix the place once. The residual
             * includes the soft knee on the very loudest combined peaks. */
            const uint8_t *flash=sg_amb_flash;
            sg_amb_flash=0;
            app_audio(mix,256);
            sg_amb_flash=flash;
            memcpy(dry,mix,sizeof dry);
            sg_mix_field(mix,256,4096);
            for(unsigned k=0;k<3;k++) for(unsigned i=0;i<512;i++) {
                int v=!k?mix[i]:k==1?dry[i]:mix[i]-dry[i];
                v=br_clip(v,-32768,32767);
                int16_t s=v; if(out[k]) fwrite(&s,2,1,out[k]);
                power[k]+=(double)v*v; if(abs(v)>peak[k]) peak[k]=abs(v);
            }
            count_+=512;
        }
        hand();
        br_app_tick();
    }
}
static void level(const char *what)
{
    printf("  %-22s",what);
    for(unsigned k=0;k<3;k++) { printf("  %s %6.1f dB peak %5.1f",!k?"all":k==1?"band":"place",
        10*log10(power[k]/count_/1073741824.+1e-12),20*log10(peak[k]/32768.+1e-9)); power[k]=0; peak[k]=0; }
    count_=0; puts("");
}
static void tap(unsigned b)
{
    fm1_in.buttons=host_pressed=1u<<b; play_ms(1);
    fm1_in.buttons=0; host_released=1u<<b; play_ms(10);
}
static void turn(unsigned k,int target,unsigned over)
{
    for(unsigned t=0;t<40;t++) {
        int now=*sg_control(sg.page,k),left=target-now;
        int d=(abs(left)+2)/3/(int)(40-t);
        if(!d && left) d=1;
        if(left<0) d=-d;
        if(d) host_encoder[ENC_KNOB1+k]=d;
        play_ms(over/40);
    }
    assert(*sg_control(sg.page,k)==target);
}
int main(int argc,char **argv)
{
    static uint8_t flash[SG_AMB_BYTES];
    assert(argc==4);
    FILE *f=fopen(argv[1],"rb"); assert(f && fread(flash,1,sizeof flash,f)==sizeof flash); fclose(f);
    assert(host_init_resources());
    memset(host_project_flash,0xff,sizeof host_project_flash);
    memset(sg_flash,0xff,sizeof sg_flash);
    static const char *const names[]={"porter","downshore","hudson","undercity"};
    int s=atoi(argv[3]); assert(s>=0 && s<4);
    sg_drawn=s;
    sg_amb_flash=flash; assert(sg_amb_here());
    for(unsigned k=0;k<3;k++) {
        char p[1024];
        int n=snprintf(p,sizeof p,"%s/%s%s.raw",argv[2],names[s],!k?"":k==1?"-band":"-place");
        assert(n>0 && n<(int)sizeof p && (out[k]=fopen(p,"wb")));
    }
    br_app_init();
    play_ms(100);
    assert(br_playing && sg.performing==SG_COUNTING && sg.dial.scene==s);
    printf("%s rhythm %d ambiance %d\n",names[s],sg.dial.weight,sg.space[1]);
    play_ms(11900); assert(sg_amb_run.last==SA_ITEMS); level("hat");
    playing_=1; play_ms(6000); level("first phrase");
    play_ms(24000); level("as played");
    turn(1,0,800); tap(BTN_FX); turn(3,0,800); play_ms(900); level("close");
    play_ms(5000); assert(!peak[2]); level("RHYTHM 0 AMBIANCE 0");
    tap(BTN_HOME); turn(1,127,800); play_ms(16000); assert(!peak[2]); level("RHYTHM 127");
    turn(1,0,800); tap(BTN_FX); turn(3,127,800); play_ms(11000); assert(peak[2]); level("AMBIANCE 127");
    tap(BTN_HOME); turn(1,127,800); play_ms(18000); level("both 127");
    tap(BTN_SEL); host_encoder[ENC_SELECT]=-64;
    play_ms(900); level("lower band");
    play_ms(5000); assert(!peak[1] && peak[2]); level("place alone");
    host_encoder[ENC_SELECT]=64; play_ms(12000); assert(peak[1] && peak[0]<32767); level("full band");
    tap(BTN_FX); host_encoder[ENC_SELECT]=-80; play_ms(6000); level("filter");
    playing_=0; play_ms(5); tap(BTN_PLAY); play_ms(2500); level("stop");
    assert(!sg_amb_run.active);
    for(unsigned k=0;k<3;k++) assert(!fclose(out[k]));
    return 0;
}
