/* SPDX-License-Identifier: GPL-3.0-only */
/* One tick is 1/64 of a beat. Keep the limb cycle and displacement
 * together. A reversed request finishes the current stride at double
 * speed before beginning the opposite one, never moonwalking. */
typedef struct { int16_t elapsed; int8_t leg, here; } sa_visit;
typedef struct { uint8_t threshold, enter8, leave8, wait; } sa_path_spec;
static int sa_stride(sa_visit *v,const sa_path_spec *path,int dt,int value)
{
    int want=value>=path->threshold;
    if(v->leg && v->elapsed<=0 && want==v->here) v->leg=0;
    for(;;) {
        if(!v->leg) {
            if(want==v->here) return 0;
            v->leg=want?1:-1;
            v->elapsed=-(int)path->wait;
        }
        v->elapsed+=dt*(want==v->here?2:1);
        int length=(v->leg>0?path->enter8:path->leave8)*8;
        if(v->elapsed<length) {
            int at=v->elapsed<0?0:v->elapsed;
            return v->leg*(1+(127*at+length/2)/length);
        }
        v->here=v->leg>0;
        v->leg=dt=0;
    }
}

static void sa_visitors(Dx *d,int page,unsigned dt,int fresh)
{
    static const sa_path_spec forest[]={{1,20,16,0},{61,20,16,26},{102,16,14,54},{20,32,24,8}};
    static const sa_path_spec rails[]={{1,28,28,0},{15,24,24,0},{82,32,32,0}};
    static const sa_path_spec birds[]={{1,23,20,0},{1,23,20,13},{1,23,20,26},{1,23,20,39}};
    static sa_visit visitor[4];
    static uint8_t takeoff;
    const sa_path_spec *cast=page==SG_FX && sa.scene==SG_WOODS?forest:
        page==SG_FX && sa.scene==SG_TRAIN?rails:
        page==SG_MIX && sa.scene==SG_SURF?birds:0;
    if(!cast) return;
    if(fresh) {
        memset(visitor,0,sizeof visitor);
        takeoff=dt=0;
    }
    int value=d->v[cast==birds];
    for(int i=0;i<(cast==rails?3:4);i++) {
        int pose=sa_stride(&visitor[i],cast+i,dt,value);
        if(cast==forest && i==3) {
            d->deer=(pose>0)-(pose<0);
            d->stride=pose<0?-pose-1:pose?pose-1:0;
        } else d->animal[i]=pose;
    }
    if(cast==birds) {
        if(value || !d->animal[0]) takeoff=value;
        else {
            /* Ease from the last visible altitude when a fader closes. */
            int a=br_clip(-d->animal[0]-1,0,80);
            d->v[1]=(takeoff*(512000-a*a*(240-2*a))+256000)/512000;
        }
    }
}

/* The transport gives the current quarter and 128ths within it.
 * Sample that clock once per complete picture, including on external
 * clock. While stopped, the fire and wildlife idle at the current BPM. */
static unsigned sa_clock(Dx *d,unsigned ms,int focus)
{
    static uint16_t tick,remainder;
    static uint8_t bar_tick,running;
    unsigned now=(br_global_beat*64u+(br_transport_phase>>1))&255u;
    unsigned dt=0;
    if(br_playing) {
        if(running) dt=(now-bar_tick)&255u;
        else tick=now;
        bar_tick=now;
        remainder=0;
    } else {
        unsigned part=remainder+(ms>250?250:ms)*br_bpm*64u;
        dt=part/60000u;
        remainder=part%60000u;
    }
    unsigned old=tick>>7;
    tick=(tick+dt)&4095;
    dx_clock(d,tick,focus);
    d->playing=!!br_playing;
    /* Hold the arrival decision for the full half bar. A car already
     * on the street drives out even when Ambiance goes to zero. */
    if(!br_playing) sa.cars=0;
    else {
        unsigned n=running?((tick>>7)-old)&31u:1;
        if(n) {
            unsigned incoming=hp_road(tick,sg.space[1]);
            sa.cars=((sa.cars<<n)&7u)|(incoming&((1u<<n)-1u));
            if(sa.cars&1) ++sg_amb.car;
        }
    }
    /* In ht_motion the doors close at tick 184 and movement begins at 192. */
    if(br_playing && ((tick-192u)&1023u)<dt) ++sg_amb.train;
    running=d->playing;
    d->road=sa.cars;
    return dt;
}
