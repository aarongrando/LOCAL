/* SPDX-License-Identifier: GPL-3.0-only */
/* Learn on the player's clock only. Rehearsing a forecast, REC and a
 * generated note never reach this code. Low confidence phrases make
 * way first. Matching a previous phrase preserves its slot in the song. */
static void sg_collect(sg_theme v,unsigned stress)
{
    sg_theme *bank=sg_saved.bank[sg_user.selected];
    unsigned slot=0, weakest=100;
    for(unsigned j=0;j<SG_THEMES;j++) {
        sg_theme *old=bank+j;
        if(old->weight && sg_alike(&v.head,&old->head,1)) {
            slot=j;
            /* Keep the established rhythm through a one-step wobble
             * and favour a complete ending over a truncated one. */
            if(!v.fourth || old->fourth) v=*old;
            v.weight=br_clip(old->weight+8,0,40);
            break;
        }
        /* Let the currently sounding figure finish its answer. */
        if((sg.now.detail.tail.accent&SG_PERSONAL) && j==(sg.now.course.order&3) &&
           old->weight) continue;
        if(old->weight<weakest) { slot=j; weakest=old->weight; }
    }
    for(unsigned j=0;j<SG_THEMES;j++) if(bank[j].weight>1) --bank[j].weight;
    bank[slot]=v;
    uint8_t *marks=sg_saved.stress+sg_user.selected;
    *marks=(*marks&~(3u<<(2*slot)))|(stress<<(2*slot));
    /* Two low bits select a slot. Each new statement offers it once
     * to both projected bars, without taking a turn on either read. */
    sg_ear.input=(sg_ear.input>=248?4:(sg_ear.input&252)+4)|slot;
    sg_changed();
    sg.replan=1;
}

/* A measured group of three or four attacks, or the next group after
 * a breath. Don't keep overlapping windows of the same run. Fold rolls
 * on a single attack and leave uncertain contacts with the live player. */
static void sg_gather(int finish)
{
    if(!sg_ear.unscored || (!finish && sg.since<sg_ear.unscored)) return;
    /* A fourth key still down has no measured gate yet. Wait briefly
     * for its lift before deciding which note the player leaned on. */
    if(!finish && sg.holding && sg.since<3) return;
    if(sg.holding) sg_measure_gate();
    sg_ear.unscored=0;
    unsigned count=sg.take.count;
    while(sg_ear.first+3u<=count) {
        sg_hit hit[4];
        unsigned n=0,i=sg_ear.first;
        int t=0;
        for(;i<count && n<4;i++) {
            sg_hit h=sg.take.hit[i];
            if(sg_brush(&sg.take,i,sg_user.selected,sg_kept())) continue;
            h.phase=sg_placed(i);
            int time=h.step*256+h.phase;
            if(n && time-t<128) continue;
            /* Keep long calls intact in the live take. If the third
             * onset needs more than a bar, remember a half-time
             * outline rather than discarding a slow or held phrase. */
            if(n && time-(hit[0].step*256+hit[0].phase)>(n<3?24*256:12*256+127)) break;
            t=time;
            hit[n++]=h;
        }
        if(!finish && i==count && n<4 && sg.since<5) { sg_ear.unscored=5; return; }
        if(n<3) {
            if(i==count) break;
            ++sg_ear.first;
            continue;
        }
        if(n==3 && t-hit[0].step*256-hit[0].phase>12*256+127) {
            unsigned origin=hit[0].step*256+hit[0].phase;
            for(unsigned j=0;j<3;j++) {
                unsigned at=(hit[j].step*256+hit[j].phase-origin+256)>>9;
                hit[j].step=br_clip(at,j?hit[j-1].step+1:0,10+j);
                hit[j].phase=0;
            }
        }
        sg_theme v={.head=sg_window(hit),.weight=5};
        if(n==4) {
            unsigned at=(t-hit[0].step*256-hit[0].phase+128)>>8;
            if(at>v.head.gap[0]+v.head.gap[1]) v.fourth=(at<<4)|hit[3].note;
        }
        /* Keep a one-pitch hook when its rhythm has a shape. A row of
         * plain subdivisions still belongs to the player alone. Give
         * syncopation, a long landing and a change of direction a small
         * head start. A second statement outranks all three together. */
        int a=hit[1].note-hit[0].note,b=hit[2].note-hit[1].note;
        unsigned u=v.head.gap[0],w=v.head.gap[1];
        int rhythm=u!=w || (v.fourth && (v.fourth>>4)!=u+2*w) ||
                   (u==3 && (v.fourth || hit[1].gate>=hit[0].gate+8));
        if(u && (a || b || (v.fourth && hit[2].note!=hit[3].note) ||
           (rhythm && u+w>=4 && (sg_user.selected==SG_TRAIN || sg_user.selected==SG_PORTER)))) {
            v.weight+=rhythm+(a*b<0)+(hit[n-1].gate>=32);
            /* The FM-1 keys have no velocity. Lean into a syllable
             * by holding it. Ignore differences under half a step. */
            unsigned stress=0;
            for(unsigned j=1;j<3u+!!v.fourth;j++)
                if(hit[j].gate>hit[stress].gate+7) stress=j;
            sg_collect(v,stress);
        }
        sg_ear.first=i;
    }
}
