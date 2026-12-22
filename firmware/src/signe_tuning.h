/* SPDX-License-Identifier: GPL-3.0-only */
/* Local composes, remembers and locks everything in the major scale its
 * models learned. The key and the scale of a place come in last, as a note
 * turns into a pitch: in the engine, for a live key, a repeat, a chord or a
 * frozen loop, and on the way out over USB. So a turn reaches the whole
 * band at once, and no saved note is ever rewritten.
 *
 * A scale keeps seven notes. Each degree moves to its own place in it, and
 * a passing note stays the same distance above the degree under it. */
enum { SG_KEYS=12, SG_OWN_KEY=5, SG_SCALED=83 };
static const struct { char name[11]; uint8_t step[7]; } sg_scales[]={
    {"MAJOR",{0,2,4,5,7,9,11}},{"LYDIAN",{0,2,4,6,7,9,11}},
    {"MIXOLYDIAN",{0,2,4,5,7,9,10}},{"DORIAN",{0,2,3,5,7,9,10}},
    {"MINOR",{0,2,3,5,7,8,10}},{"HARM MINOR",{0,2,3,5,7,8,11}},
    {"PHRYGIAN",{0,1,3,5,7,8,10}}
};
enum { SG_SCALE_COUNT=sizeof sg_scales/sizeof *sg_scales };
/* KNOB 1 and KNOB 2 on EDIT. The key counts from five semitones below the
 * place's own to six above, so every root comes up once. */
static uint8_t sg_scale[4]={SG_OWN_KEY};
static unsigned sg_scale_root(void)
{
    return (sg_records[sg_user.selected].tonic+sg_current()->dial.key-6+sg_scale[0]-SG_OWN_KEY)%12;
}
/* Which of the twelve notes are in the scale, from C up. */
static unsigned sg_scale_notes(void)
{
    unsigned notes=0;
    for(unsigned d=0;d<7;d++) notes|=1u<<(sg_scale_root()+sg_scales[sg_scale[1]].step[d])%12;
    return notes;
}
static void sg_tune(void)
{
    const uint8_t *major=sg_scales[0].step,*step=sg_scales[sg_scale[1]].step;
    unsigned tonic=sg_records[sg_user.selected].tonic+sg_current()->dial.key-6;
    int8_t turn[12];
    for(unsigned n=0;n<12;n++) {
        unsigned d=6;
        while(major[d]>n) --d;
        turn[(tonic+n)%12]=sg_scale[0]-SG_OWN_KEY+step[d]-major[d];
    }
    BR_FOREGROUND_MUTATE(for(unsigned n=0;n<12;n++) sg_tuning[n]=turn[n];);
}
/* SG_SCALED identifies scale data in a held recipe. Untagged ARP holds and invalid values
 * select the default key of the place in major. */
/* The tagged weight stores the reverb send XOR Air. Zero preserves the Air send, including a
 * saved zero. Ignore the weights of untagged ARP holds. */
static unsigned sg_recalled_reverb(const sg_place_state *p)
{
    return p->space[1]^(p->held.scene==SG_SCALED?p->held.weight&127:0);
}
static void sg_recall_scale(void)
{
    const sg_recipe *r=&sg_current()->held;
    int known=r->scene==SG_SCALED && r->key<SG_KEYS && r->bar<SG_SCALE_COUNT;
    sg_scale[0]=known?r->key:SG_OWN_KEY;
    sg_scale[1]=known?r->bar:0;
    sg_tune();
}
static void sg_pack_settings(void)
{
    unsigned split=sg.reverb^sg.space[1];
    int own=sg_scale[0]==SG_OWN_KEY && !sg_scale[1] && !split;
    sg_current()->repeat=0;
    sg_current()->held=own?(sg_recipe){0}:(sg_recipe){.scene=SG_SCALED,.bar=sg_scale[1],
                                                     .key=sg_scale[0],.weight=split};
}
static void sg_keep_scale(void)
{
    sg_pack_settings();
    sg_tune();
    sg_changed();
}
