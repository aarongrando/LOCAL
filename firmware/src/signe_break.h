/* SPDX-License-Identifier: GPL-3.0-only */
/* UNDERCITY. All three players count the same four-bar phrase. Stay
 * on the sixteenth grid throughout. Drop the snare to beat three,
 * let the chords ring and make space in the hook for the return. */
/* A#m9, F#maj9, C#maj9 and G#9sus. The roots belong to the
 * bass. The top two parts move through the changes together. */
/* High nibble is the sixteenth. Low nibble counts from degree ten,
 * as in sg_syllable. A zero ends the line. */
static const uint8_t sg_train_line[][4]={
    {0x3b,0x6a,0x98,0xe6}, {0x27,0x68},
    {0x3b,0x6a,0x98,0xdc}, {0x06,0x75,0xa4},
    /* On the return, change only the two answering bars. */
    {0x27,0x68,0xbb,0}, {0x0c,0x5b,0x89,0xb8}
};
static const uint8_t sg_train_hold[][4]={
    {37,24,51,22},{43,69},{39,24,53,24},{57,33,61}
};
static const uint8_t sg_shells[][5]={
    {0,10,12,7,11},{2,9,12,4,7},{0,7,16,7,10},{2,10,12,5,9}
};
static void sg_shell(unsigned at,unsigned bar,int base,int flip,int velocity,int length)
{
    const uint8_t *ch=sg_shells[bar];
    sg_note(1,at,base+ch[2]+(flip?ch[3]:0),velocity,length,
            flip?(ch[4]-ch[3])|((12-ch[3])<<5):ch[3]|(ch[4]<<5));
}
static SG_SCORE_CALL void sg_break(const sg_bar *b,unsigned start,unsigned parts,int base,unsigned edits)
{
    unsigned bar=b->detail.form&3, section=b->detail.form>>2,weight=b->weight;
    int quiet=section==SG_VOICES, rise=section==SG_LIFT;
    int half=section==SG_RHYTHM || quiet || (rise && bar<2);
    /* The full band plays the original. Its drops take turns at
     * leaving out the piano or the sub for the first two bars. The
     * drum bars also change places. */
    unsigned other=b->twist[1]^(b->twist[1]>>2),pocket=(bar+(section?other:0))&3;
    unsigned out=bar<2?other&(quiet?1:section==SG_RHYTHM?2:0):0;
    static const uint16_t foot[][4]={
        {0x0401,0x0481,0x0401,0x0481},
        {0x0801,0x0841,0x0801,0x0041}
    };
    static const uint16_t hat[][4]={
        {0x5545,0x4585,0x4565,0x2545},
        {0x4444,0x4424,0x44c4,0x2544}
    };
    const uint8_t *ch=sg_shells[bar];
    for(unsigned i=0;i<16;i++) {
        unsigned at=start+i, bit=1u<<i;
        for(unsigned p=0;p<3;p++) if(parts&(1u<<p)) {
            br_part[p].step[at]=0;
            br_seq_synth_length[p][at]=0;
            br_seq_synth_micro[p][at]=0;
            sg_step_phase[p][at]=0;
        }
        if(!(parts&8)) continue;
        int ghost=i==((bar&1)?5:7);
        unsigned drums=weight && (foot[half][pocket]&bit);
        if(weight>25 && ((half?0x0100:0x1010)&bit)) drums|=2;
        if(weight>44 && (hat[half][pocket]&bit)) drums|=4;
        if(weight>58 && !half && ghost && bar!=1) drums|=2;
        if(weight>54 && i==((bar&1)?14:7)) drums|=8;
        if(weight>90 && (i==15 || i==3)) drums|=4;
        if(quiet || (rise && !bar)) drums&=i?i==8?2:0:1;
        if(bar==3 && i>=14) drums=0;
        br_seq_kit_velocity[at][0]=!i?119:i==10?112:83;
        br_seq_kit_velocity[at][1]=ghost?23:quiet?49:half?88:101;
        br_seq_kit_velocity[at][2]=(i&1)?36:(i&2)?69:49;
        br_seq_kit_velocity[at][3]=60;
        for(unsigned lane=0;lane<4;lane++)
            br_seq_kit_micro[at][lane]=lane==2?(drums&4) && (i&1):
                lane==1 && i==8 && (drums&2);
        br_part[3].step[at]=drums;
    }
    if((parts&1) && !(out&1)) {
        if(!b->detail.bass || half)
            sg_note(0,start,base+sg_sub_root[bar],98,half?180:110,0);
        else sg_bass_play(b,start,base);
    }
    if((parts&2) && !(out&2)) {
        sg_shell(start+ch[0],bar,base,edits&SG_VOICING,73,half?181:106);
        if(!half && (bar&1)) sg_shell(start+ch[1],bar,base,0,53,bar==3?56:50);
    }
    if(!(parts&4)) return;
    /* Return to the three-note head over the third chord, then answer
     * it higher. A smaller echo of that contour survives the drop. */
    for(unsigned j=0;j<4;j++) {
        unsigned n=sg_train_line[bar][j];
        if(!n || (quiet && j) || (half && j>1)) break;
        int shift=j==1 && (edits&SG_REPLY)?(bar==1?-3:bar==3?2:-4):0;
        if(j==3 && (edits&SG_ENDING)) shift=bar==2?-3:3;
        sg_note(2,start+(n>>4),base+sg_pitch(10+(n&15))+shift,j&1?65:76,
                sg_train_hold[bar][j]+(half?24:0),0);
    }
    if(edits&SG_SYNCOPATE) sg_reshape(2,start,5);
}
