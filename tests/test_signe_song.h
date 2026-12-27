/* SPDX-License-Identifier: GPL-3.0-only */
/* The opening, two-bar identity, accompaniment over occupied steps,
 * old material after a contrast, printed notes and bank are separate
 * promises. Do not infer any of them from the name of a section. */
static unsigned check_sung_line(const sg_bar *b,unsigned block)
{
    assert(b->twist[0]==SG_SONG);
    unsigned n=0, last=0;
    for(unsigned t=0;t<16;t++) {
        unsigned at=block*16+t, word=br_part[2].step[at];
        if(!(word&BR_STEP_ON)) continue;
        assert(n<6);
        unsigned pair=sg_syllable(b,n);
        assert((pair&15) && (pair>>4)==t);
        assert(BR_STEP_NOTE(word)==sg_tonic(&b->recipe,0)+sg_pitch(10+(pair&15)));
        assert(t>=last && br_seq_synth_length[2][at]>0);
        last=t+(br_seq_synth_length[2][at]+15)/16;
        assert(last<=16);
        ++n;
    }
    assert(!sg_syllable(b,n));
    return n;
}

/* Sweep every four-key combination on the FM-1, including octaves at
 * the ends of the keybed. Rotate the scene, rhythm, lane and variant
 * independently. A short or rolled last note must not overwrite an
 * earlier attack, wrap onto the downbeat or index a missing weight. */
static void check_lead_range(void)
{
    unsigned extended=0,octaves=0;
    for(unsigned h=0;h<65536;h++) {
        unsigned r=sg_roll(h+71);
        sg_line player={.on=1};
        unsigned first=(r>>12)%6+1,second=(r>>16)%5+1;
        sg_theme bank[4]={{{{h&15,(h>>4)&15,(h>>8)&15},{first,second}},
                         ((first+second+1)<<4)|(h>>12),6}};
        sg_bar b={.scene=r%4,.drift=1+((r>>8)%127),.key=6,.clock=4};
        sg_pattern(&b.recipe,r>>28);
        for(unsigned i=0;i<16;i++) player.degree[i]=1+((h>>(4*(i>>2)))&15);
        sg_lead(&b,&player,(r>>2)&1,bank);
        assert(b.twist[0]==SG_SONG && (b.detail.tail.accent&SG_PERSONAL));
        unsigned count=0,t=0;
        for(;count<6;count++) {
            unsigned n=sg_syllable(&b,count);
            if(!(n&15)) break;
            if(count) assert((n>>4)>t);
            t=n>>4;
            assert(t<16);
        }
        assert(count>=3 && !sg_syllable(&b,count));
        if(count>4) ++extended;
        int a=h&15,c=(h>>4)&15;
        if(abs(c-a)==7 && ((h>>8)&15)==a && (h>>12)==c) {
            assert((int)(sg_syllable(&b,1)&15)-(int)(b.bar&15)==c-a);
            ++octaves;
        }
    }
    assert(extended>10000 && octaves==18);
    printf("65536 four-key shapes, %u melodic extensions, %u alternating octaves\n",extended,octaves);
}

static void check_lead_lights(const sg_bar *b,unsigned count)
{
    sg.now=*b;
    sg_ear.heard=sg_ear.heard_age=0;
    br_part[2].sound.mute=0;
    br_part[2].sound.level=80;
    int offset=0;
    unsigned lamps=0;
    for(unsigned i=0;i<16;i++) {
        sg_overhear(i);
        if(!(br_part[2].step[i]&BR_STEP_ON)) { assert(!sg_ear.lamp); continue; }
        int n=sg_syllable(b,lamps)&15;
        assert(sg_ear.lamp>=1 && sg_ear.lamp<=16);
        if(!lamps) offset=sg_ear.lamp-n;
        assert(sg_ear.lamp-n==offset);
        ++lamps;
    }
    assert(lamps==count && !!sg_ear.heard_age==(count>=3));
    br_part[2].sound.mute=1;
    sg_ear.heard_age=0;
    for(unsigned i=0;i<16;i++) {
        sg_overhear(i);
        assert(!sg_ear.lamp && !sg_ear.heard_age);
    }
    br_part[2].sound.mute=0;
}

/* Same score, opposite calls. The old call fills a rest, never the
 * first key of a new line. Only the unsounded landing may move. */
static void check_cadences(void)
{
    const sg_theme bank[4]={{{{4,6,4},{2,2}},0,6}};
    sg_drop_tracks();
    sg_empty();
    for(unsigned s=0;s<4;s++) for(unsigned lane=0;lane<2;lane++) {
        sg_user.selected=s;
        sg_user.kept[s]=(lane+1)%3;
        sg.tape=(sg_line){.on=1};
        sg_bar written={.scene=s,.key=6,.weight=72,.drift=37,.clock=11,.feel=SG_GROUP,
                        .detail={.form=2},.course={.input=1,.entry={17}}};
        sg.dial=written.recipe;
        sg_pattern(&written.recipe,0);
        sg_blank_line(&written,lane);
        sg_lead(&written,&sg.tape,lane,bank);
        unsigned i=written.ending,t=sg_syllable(&written,i)>>4;
        assert(i>=3 && i<6 && t>=6);
        int prev=sg_syllable(&written,i-1)&15;
        int root=sg_tonic(&written.recipe,lane);
        sg_bar up=written,down=written;
        for(int j=0;j<=4;j+=2) {
            up.pitch[j]=sg_performance(lane,root+sg_pitch(4+j));
            down.pitch[j]=sg_performance(lane,root+sg_pitch(8-j));
            up.gate[j]=down.gate[j]=11;
        }
        sg_write(&written,0);
        sg.pos=br_step_pos[0]=t-1;
        sg.size=1;
        sg.memory[3]=down;
        sg.memory[3].ending=0;
        sg.now=written;
        int rise=sg_call_direction(&written,lane,t);
        assert(rise && rise*sg_call_direction(&up,lane,t)<0);
        sg.now.pitch[0]=up.pitch[0]; sg.now.gate[0]=11;
        assert(!sg_call_direction(&sg.now,lane,t));
        /* One fresh key after two loop notes cannot state a new
         * direction. The next key completes the call, even across
         * the bar line before a reply. */
        sg.now=up;
        sg.now.fresh=1u<<4;
        assert(!sg_call_direction(&sg.now,lane,t));
        sg.now.fresh|=1u<<2;
        sg_bar pair=up;
        pair.pitch[0]=sg_performance(lane,0);
        int turn=sg_call_direction(&pair,lane,t);
        assert(turn && sg_call_direction(&sg.now,lane,t)==turn);
        sg.memory[3]=sg.now;
        sg.memory[3].ending=0;
        assert(sg_call_direction(&written,lane,t)==turn);
        sg.now.fresh=1u<<2;
        assert(!sg_call_direction(&sg.now,lane,t));
        sg.memory[3]=down;
        sg.memory[3].ending=0;
        sg.now=up;
        sg.now.gate[0]=16*t;
        assert(!sg_call_direction(&sg.now,lane,t));
        /* A written ending is not proof of an answer. The call
         * held through that ending is eligible after release. */
        sg.memory[3]=sg.now;
        assert(sg_call_direction(&written,lane,t));
        sg.memory[3]=down;
        sg.memory[3].ending=0;
        sg.now=up;
        for(unsigned j=0;j<9;j++) {
            sg.now.pitch[j]=up.pitch[0]; sg.now.gate[j]=8;
        }
        assert(!sg_call_direction(&sg.now,lane,12));
        int end=sg_syllable(&written,i)&15;
        sg_bar blocked=(end-prev)*rise>0?up:down;
        sg.now=blocked;
        sg_write(&sg.now,0);
        unsigned old=br_part[2].step[t];
        sg.cued=1; sg_breath(); sg.cued=0;
        sg.holding=1; sg_breath(); sg.holding=0;
        sg.dial.drift=0; sg_breath(); sg.dial.drift=37;
        sg_tracks[2].count=1; sg_breath(); sg_tracks[2].count=0;
        sg_tracks[2].cleared=1; sg_breath(); sg_tracks[2].cleared=0;
        br_step_pos[0]=t; sg_breath(); br_step_pos[0]=sg.pos;
        assert(br_part[2].step[t]==old && !memcmp(&sg.now,&blocked,sizeof blocked));
        sg_breath();
        assert(br_part[2].step[t]!=old);
        sg.memory[3]=sg.now;
        assert(!sg_call_direction(&written,lane,t));
        /* New pickups after an answer can still carry over. */
        for(unsigned j=14;j<=15;j++) {
            sg.memory[3].pitch[j]=up.pitch[(j-14)*2];
            sg.memory[3].gate[j]=11;
        }
        assert(sg_call_direction(&written,lane,t));
        sg.memory[3]=down;
        sg.memory[3].ending=0;
        for(int hand=0;hand<=1;hand++) {
            sg.now=hand?up:written;
            sg_write(&sg.now,0);
            sg_write(&sg.now,1);
            sg_breath();
            int degree=sg_syllable(&sg.now,i)&15;
            int reply=hand?-rise:rise;
            assert((degree-prev)*reply>0 && sg_distance(degree,prev)<=3);
            if((end-prev)*reply>0) assert(degree==end);
            unsigned c=(degree+17-sg_chord_at(&sg.now,t))%7;
            assert(degree==end || !c || c==2 || c==4);
            check_sung_line(&sg.now,0);
            sg_clip clip;
            sg_detail detail;
            sg_pack_bar(&clip,&detail,&sg.now);
            sg_bar back=sg_unpack_bar(&clip,detail);
            sg_write(&back,2);
            for(unsigned p=0;p<4;p++) for(unsigned j=0;j<16;j++) {
                unsigned w=br_part[p].step[j];
                if(p!=2 || j!=t) assert(w==br_part[p].step[16+j]);
                assert(w==br_part[p].step[32+j]);
                if(p<3) assert(br_seq_synth_length[p][j]==br_seq_synth_length[p][16+j]);
            }
        }
        sg_checkpoint(lane+1);
        sg.now=blocked;
        sg_undo();
        assert(!sg_call_direction(&sg.now,lane,t));
    }
    /* Move the highest note across both octave boundaries after
     * the first lamp. The player must still be able to play it back. */
    br_part[2].sound.mute=0;
    br_part[2].sound.level=80;
    for(int k=15;k<=22;k+=7) {
        sg.now=(sg_bar){.key=6,.bar=k-10,.twist={SG_SONG,0,0x20|(k-10),0x40|(k-10)},
                        .ending=3,.detail={.tail.note={0x80|(k-11)}}};
        sg_blank_line(&sg.now,0);
        sg_write(&sg.now,0);
        sg_overhear(0);
        int first=sg_ear.lamp;
        sg.now.detail.tail.note[0]=0x80|(k-7);
        sg_write(&sg.now,0);
        sg_overhear(8);
        assert(first && sg_ear.lamp==first+3);
    }
    sg_empty();
    puts("Keys and bass: fresh calls, rests, held notes, Lead ownership, clock and REC passed");
}

static void check_song_model(void)
{
    check_lead_range();
    check_cadences();
    sg.cued=0;
    unsigned bars=0, melodies=0, returns=0, rests=0;
    const sg_theme bank[4]={
        {{{2,4,3},{3,2}},0x87,16},{{{7,5,2},{2,3}},0x93,5},
        {{{0,2,4},{4,2}},0,6},{{{3,3,1},{2,4}},0,9}
    };
    for(unsigned s=0;s<4;s++) for(unsigned lane=0;lane<2;lane++) {
        if(!lane) {
            uint8_t digest[3][4];
            sg_bar now=sg.now;
            sg_history memory=sg_saved;
            for(unsigned i=0;i<3;i++) {
                sg_probe_answer(48+s*3+i,digest[i]);
                for(unsigned j=0;j<i;j++) assert(memcmp(digest[i],digest[j],4));
            }
            assert(!memcmp(&memory,&sg_saved,sizeof memory) && !memcmp(&now,&sg.now,sizeof now));
        }
        sg_line full={.on=1};
        /* Leave no holes. A lead still sings above bass or keys. */
        for(unsigned i=0;i<16;i++) { full.degree[i]=1+(i/4); full.length[i]=19; }
        for(unsigned r=0;r<6;r++) {
            sg_bar prev={.feel=SG_SUPPORT};
            unsigned bit=0,seen=0;
            for(unsigned k=1;k<=272;k++) {
                sg_bar b={.scene=s,.key=6,.weight=72,.drift=r==5?112:37,.feel=SG_GROUP};
                sg_pattern(&b.recipe,r);
                sg_section(&b,&prev,6,18,17*r+31);
                unsigned salt=sg_seed(s)+b.clock*29+17*r+31;
                sg_choose_theme(&b,&prev,bank,4,salt);
                unsigned choice=1u<<(b.course.order&3),form=b.detail.form>>2;
                unsigned order=0;
                for(unsigned i=0;i<4;i++) order|=1u<<((b.course.order>>(i*2))&3);
                assert(order==15);
                if(k==4) assert(choice==1 && form==SG_FULL);
                if(k&1 && k>1) assert(choice==bit);
                if(seen&choice && choice!=bit) ++returns;
                seen|=choice;
                bit=choice;
                sg_blank_line(&b,lane);
                sg_lead(&b,&full,lane,bank);
                sg_write(&b,0);
                unsigned n=check_sung_line(&b,0);
                if(r==0) check_lead_lights(&b,n);
                if(form==SG_FULL) {
                    assert(n>=(s==SG_WOODS?2:3));
                    melodies+=n;
                }
                if(!n) {
                    assert(form==SG_RHYTHM && !(b.detail.form&3));
                    ++rests;
                }
                sg_clip clip;
                sg_detail detail;
                sg_pack_bar(&clip,&detail,&b);
                sg_bar decoded=sg_unpack_bar(&clip,detail);
                sg_write(&decoded,1);
                for(unsigned p=0;p<4;p++) for(unsigned i=0;i<16;i++) {
                    assert(br_part[p].step[i]==br_part[p].step[i+16]);
                    if(p!=3) {
                        assert(br_seq_synth_length[p][i]==br_seq_synth_length[p][i+16]);
                        assert(sg_step_phase[p][i]==sg_step_phase[p][i+16]);
                    }
                }
                prev=b;
                ++bars;
            }
            assert(seen==15);
        }
    }
    assert(returns>1000 && rests>200);
    printf("%u bars over continuous hands, %u full-band lead notes, %u changes back, %u breaths\n",
           bars,melodies,returns,rests);
}

/* The written progression has four bars even if the player asks for
 * no variation. Reopening Drift must not rewind the next chord. */
static void check_train_turns(void)
{
    static const uint8_t root[]={34,30,37,32};
    static const uint8_t hook[6][4]={
        {73,72,68,65},{66,68},{73,72,68,75},{65,63,61},
        {66,68,73},{75,73,70,68}
    };
    static const uint8_t step[6][4]={
        {3,6,9,14},{2,6},{3,6,9,13},{0,7,10},
        {2,6,11},{0,5,8,11}
    };
    sg_line bass={.on=1,.degree={[0]=1,[8]=1}};
    sg_theme empty[4]={0};
    sg_bar start={.scene=SG_TRAIN,.key=6,.weight=72},prev={.feel=SG_SUPPORT};
    sg_pattern(&start.recipe,0);
    for(unsigned k=0;k<16;k++) {
        unsigned bar=k&3;
        sg_bar b=start;
        sg_section(&b,&prev,2,24,0);
        assert(!b.clock && b.detail.form==bar);
        sg_write(&b,0);
        assert(BR_STEP_NOTE(br_part[0].step[0])==root[bar]);
        prev=b;
        sg_bar live=start;
        live.drift=37;
        sg_section(&live,&b,2,24,0);
        assert(live.clock && (live.detail.form&3)==((bar+1)&3));
        b.clock=k+5;
        b.drift=37;
        b.course.order=k/4; /* Try each empty theme slot. */
        sg_lead(&b,&bass,0,empty);
        assert(b.twist[0]==SG_SONG && !(b.detail.tail.accent&SG_PERSONAL));
        sg_write(&b,1);
        unsigned line=(k>=4 && k<12 && (bar&1))?4+bar/2:bar;
        unsigned j=0;
        for(unsigned t=0;t<16;t++) {
            unsigned note=BR_STEP_NOTE(br_part[2].step[16+t]);
            if(line==bar) assert(note==BR_STEP_NOTE(br_part[2].step[t]));
            if(note) {
                assert(j<4 && t==step[line][j] && note==hook[line][j]);
                ++j;
            }
        }
        assert(j==4 || !hook[line][j]);
        sg_clip clip;
        sg_detail detail;
        sg_pack_bar(&clip,&detail,&b);
        sg_bar back=sg_unpack_bar(&clip,detail);
        sg_write(&back,2);
        for(unsigned i=0;i<16;i++) {
            assert(br_part[2].step[16+i]==br_part[2].step[32+i]);
            assert(br_seq_synth_length[2][16+i]==br_seq_synth_length[2][32+i]);
        }
        sg_bar quiet=start;
        quiet.drift=37;
        quiet.clock=k+9;
        quiet.detail.form=4*SG_VOICES+bar;
        sg_lead(&quiet,&bass,0,empty);
        sg_write(&quiet,2);
        j=2*(bar&1);
        for(unsigned t=0;t<16;t++) {
            unsigned note=BR_STEP_NOTE(br_part[2].step[32+t]);
            if(!note) continue;
            unsigned head=bar&2;
            assert(j<4 && t==((2*step[head][j])&15) && note==hook[head][j]);
            unsigned length=(j&1)?(bar==3?88:56):(bar&1)?104:93;
            assert(br_seq_synth_length[2][32+t]==length);
            ++j;
        }
        assert(j==2+2*(bar&1));
        sg_pack_bar(&clip,&detail,&quiet);
        back=sg_unpack_bar(&clip,detail);
        sg_write(&back,3);
        for(unsigned i=0;i<16;i++) {
            assert(br_part[2].step[32+i]==br_part[2].step[48+i]);
            assert(br_seq_synth_length[2][32+i]==br_seq_synth_length[2][48+i]);
        }
    }
}

/* The hand owns Lead, including its rests. The untouched Keys
 * part can carry the harmony unless the lead holds into this bar. */
static void check_train_piano(void)
{
    assert(sg_kept()==2 && !sg_tracks[2].count);
    sg_phrase take=sg.take;
    for(unsigned i=0;i<8;i++) {
        unsigned tied=i>>2;
        sg.take=(sg_phrase){.count=2,.hit={{0,0,0,36},{4,0,0,tied?231:27}}};
        sg_bar next={.scene=SG_TRAIN,.weight=72,.key=6,.drift=37,.clock=5+i,
                     .detail.form=i&3};
        sg_pattern(&next.recipe,0);
        sg_follow(&next,0,1,3,0);
        assert(next.played==2 && sg_bars==2);
        assert(tied?next.twist[0]>=SG_EXCHANGE:next.twist[0]==SG_PATTERN);
        sg_write(&next,0);
        unsigned at=(i&1)?2:0;
        unsigned chord=br_part[1].step[at];
        if(!tied) assert(br_chord_word_valid(chord) && (chord&31) && (chord>>5&31));
        sg_clip clip;
        sg_detail detail;
        sg_pack_bar(&clip,&detail,&next);
        sg_bar back=sg_unpack_bar(&clip,detail);
        sg_write(&back,1);
        for(unsigned t=0;t<16;t++) {
            assert(!br_part[2].step[t] && !br_part[2].step[t+16]);
            if(tied) assert(!br_part[1].step[t]);
            assert(br_part[1].step[t]==br_part[1].step[t+16]);
            assert(br_seq_synth_length[1][t]==br_seq_synth_length[1][t+16]);
        }
    }
    sg.take=take;
}

static void check_undercity(void)
{
    check_train_turns();
    check_train_piano();
    assert(sg_records[SG_TRAIN].tempo==168);
    sg_bar b={.scene=SG_TRAIN,.key=6,.weight=72,.drift=37,.feel=SG_GROUP};
    sg_pattern(&b.recipe,0);
    for(unsigned k=0;k<16;k++) {
        b.detail.form=k;
        sg_write(&b,0);
        unsigned phase=k&3,section=k>>2;
        int half=section==SG_RHYTHM || section==SG_VOICES || (section==SG_LIFT && phase<2);
        assert(BR_STEP_NOTE(br_part[0].step[0])==((unsigned[]){34,30,37,32})[phase]);
        unsigned t=phase&1?2:0, chord=br_part[1].step[t];
        assert(br_chord_word_valid(chord) && (chord&31) && ((chord>>5)&31));
        assert(br_seq_synth_length[1][t]>(half?160:92));
        if(!(k&1)) assert(BR_STEP_NOTE(br_part[2].step[3])==73);
        unsigned strong=0;
        for(unsigned i=0;i<16;i++) {
            /* A lift climbs from under half to full strength. */
            unsigned loud=section==SG_LIFT?45*(48+16*phase+i)/112:45;
            if((br_part[3].step[i]&2) && br_seq_kit_velocity[i][1]>=loud) {
                strong|=1u<<i;
                assert(br_seq_kit_pitch[i][1]==(half?53:58));
                assert(br_seq_kit_micro[i][1]==half);
            }
            if(!(i&3) && i) assert(!(br_part[3].step[i]&1));
            if(!half && i==10) assert(br_part[3].step[i]&1);
        }
        assert(strong==(half?0x100:0x1010));
        sg_clip c; sg_detail d;
        sg_pack_bar(&c,&d,&b); assert(d.tail.accent&SG_LEGACY);
        sg_bar restored=sg_unpack_bar(&c,d);
        sg_write(&restored,1);
        for(unsigned i=0;i<16;i++) if(br_part[3].step[i]&2) {
            assert(br_seq_kit_pitch[i][1]==br_seq_kit_pitch[i+16][1]);
            assert(br_seq_kit_micro[i][1]==br_seq_kit_micro[i+16][1]);
            assert(br_seq_kit_velocity[i][1]==br_seq_kit_velocity[i+16][1]);
        }
        for(unsigned p=0;p<4;p++) for(unsigned i=0;i<16;i++) {
            assert(br_part[p].step[i]==br_part[p].step[i+16]);
            if(p<3) assert(br_seq_synth_length[p][i]==br_seq_synth_length[p][i+16]);
        }
    }
    sg_clip old={.recipe=b.recipe,.played=SG_GROUP<<2};
    b=sg_unpack_bar(&old,(sg_detail){.bass=21});
    sg_write(&b,0);
    for(unsigned i=0;i<16;i+=4) assert(br_part[3].step[i]&1);
    assert(BR_STEP_NOTE(br_part[0].step[2])==34);
    assert(BR_STEP_NOTE(br_part[2].step[3])==70);
    for(unsigned i=0;i<16;i++) if(br_part[3].step[i]&2)
        assert(br_seq_kit_pitch[i][1]==60);
}
static void check_rhythm_hook(void)
{
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot(); sg_stop();
    sg_user.selected=SG_TRAIN;
    sg_recall(); assert(sg_prepare());
    check_undercity();
    sg.take=(sg_phrase){.count=4,.hit={{0,0,3,20},{3,0,3,18},{5,0,3,25},{8,0,3,38}}};
    sg_ear.unscored=1; sg_gather(1);
    sg_theme *v=sg_saved.bank[SG_TRAIN];
    assert(v->weight && v->head.gap[0]==3 && v->head.gap[1]==2 && v->fourth==0x83);
    sg_ear.first=0; sg_ear.unscored=1; sg_gather(1);
    assert(v->weight>=13 && !v[1].weight);
    assert((sg_saved.stress[SG_TRAIN]&3)==3);
    sg_bar b={.scene=SG_TRAIN,.key=6,.clock=17,.weight=72,.drift=37};
    sg_pattern(&b.recipe,0);
    sg_line line={0};
    sg_lead(&b,&line,0,v);
    for(int i=0;i<4;i++) {
        assert((sg_syllable(&b,i)&15)==(b.bar&15));
        assert((sg_syllable(&b,i)>>4)==2+sg.take.hit[i].step);
    }
    for(unsigned j=0;j<4;j++) {
        b.detail.form=SG_RHYTHM*4+j;
        sg_write(&b,0);
        /* One backbeat, on three. A second pass must never put the
         * old floor kick or a clap on two or four over the drop. */
        assert(br_part[3].step[0]&1);
        for(int i=0;i<16;i++) {
            assert(!!(br_part[3].step[i]&2)==(i==8));
            if(i && !(i&3)) assert(!(br_part[3].step[i]&1));
        }
    }
    /* The doubled pickup shares its pitch over a section boundary.
     * Returning after a contrasting idea restores the original entry. */
    assert((b.detail.tail.accent&15)==8);
    unsigned entrance=b.course.entry[0];
    assert(entrance);
    sg_bar tail={.scene=SG_TRAIN,.clock=21,.weight=72,.drift=37,.detail.form=3,.course=b.course};
    sg_lead(&tail,&line,0,v);
    unsigned end=0;
    for(unsigned i=0;i<6 && (sg_syllable(&tail,i)&15);i++) end=sg_syllable(&tail,i);
    assert((end>>4)==14);
    sg_bar drop={.scene=SG_TRAIN,.clock=22,.weight=72,.drift=37,.detail.form=4,.course=tail.course};
    sg_lead(&drop,&line,0,v);
    assert(sg_syllable(&drop,0)==(32|(end&15)) && !sg_syllable(&drop,1));
    drop.course.pitch=entrance==16?18:16;
    drop.detail.form=0;
    sg_lead(&drop,&line,0,v);
    assert(drop.course.pitch==entrance);
    b.weight=0;
    sg_write(&b,0);
    for(int i=0;i<16;i++) assert(!(br_part[3].step[i]&1));
    sg_stop();
}

static void check_motif_bank(void)
{
    check_rhythm_hook();
    memset(sg_flash,0xff,sizeof sg_flash);
    sg_memory_boot(); sg_stop();
    for(unsigned sc=0;sc<4;sc++) {
        sg_user.selected=sc; sg_defaults(sc); sg_recall();
        assert(sg_prepare());
        sg_turn_lane(1);
        const uint8_t notes[][3]={{2,4,3},{6,5,2},{5,4,7},{3,6,9}};
        sg_theme *bank=sg_saved.bank[sc];
        for(unsigned i=0;i<4;i++) {
            play_three(0,notes[i],2,3);
            reach(13);
            assert(!sg_favourite()->gap[0]);
            assert(bank[i].weight && !memcmp(notes[i],bank[i].head.note,3));
            assert(bank[i].head.gap[0]==2 && bank[i].head.gap[1]==3);
            for(unsigned j=i+1;j<4;j++) assert(!bank[j].weight);
            sg_stop();
        }
        assert(sg_commit());
        sg_history saved=sg_saved;
        sg_memory_boot(); play_ms(30);
        assert(sg.performing==SG_COUNTING && sg_user.selected==sc);
        assert(!memcmp(&saved,&sg_saved,sizeof saved));
        sg_stop();
        /* Give an old figure an octave and a little timing difference. */
        const uint8_t higher[]={9,11,10};
        play_three(0,higher,3,2); reach(12);
        assert(bank[0].weight>saved.bank[sc][0].weight);
        assert(bank[0].head.gap[0]==2 && bank[0].head.gap[1]==3);
        sg_stop();
        const uint8_t fresh[]={6,3,5};
        play_three(0,fresh,3,3); reach(13);
        unsigned latest=sg_ear.input&3;
        assert(latest && bank[0].weight && !memcmp(notes[0],bank[0].head.note,3));
        assert(!memcmp(bank[latest].head.note,fresh,3));
        saved=sg_saved;
        sg_phrase human=sg.take;
        unsigned marked=0,seen=0,old=0;
        for(int bar=1;bar<=68;bar++) {
            unsigned block=((sg.pos>>4)+1)&3;
            sg_bar imminent=sg.next, second=sg.ahead;
            for(int i=0;i<3;i++) sg_plan();
            assert(!memcmp(&sg.next,&imminent,sizeof imminent));
            assert(!memcmp(&sg.ahead,&second,sizeof second));
            for(unsigned p=0;p<4;p++) br_step_pos[p]=16*block;
            sg_tick();sg_keys(0,0);
            assert(!memcmp(&sg.now,&imminent,sizeof imminent));
            assert(!memcmp(&sg.next,&second,sizeof second));
            assert(!memcmp(&human,&sg.take,sizeof human));
            assert(!memcmp(&saved,&sg_saved,sizeof saved));
            unsigned n=check_sung_line(&sg.now,block);
            if(!n || bar==1) continue;
            unsigned id=sg.now.course.order&3;
            if(bar==5) assert(id==latest);
            if(old && id!=old-1 && (seen&(1u<<id))) ++marked;
            seen|=1u<<id; old=1+id;
        }
        assert(marked>=3 && __builtin_popcount(seen)>=3);
        /* REC owns the lead, not a pointer that goes stale when the bank
         * is cleared, overwritten, or read after a power interruption. */
        assert(sg_capture());
        uint32_t lead[64]; uint16_t gates[64];
        assert(sg.cued && sg.live && sg_current()->count==4);
        sg_plan();
        for(unsigned i=0;i<4;i++) {
            unsigned pos=(sg.pos+16)&48;
            for(unsigned p=0;p<4;p++) br_step_pos[p]=pos;
            sg_tick(); sg_keys(0,0);
            for(unsigned j=0;j<16;j++) {
                lead[16*i+j]=br_part[2].step[pos+j];
                gates[16*i+j]=br_seq_synth_length[2][pos+j];
            }
        }
        sg_stop();
        /* The loop must not depend on what the place remembers. */
        *sg_favourite()=(sg_idea){0};
        memset(sg_saved.bank[sg_user.selected],0,sizeof sg_saved.bank[0]);
        sg_saved.stress[sg_user.selected]=0;
        sg_changed(); assert(sg_commit()); sg_memory_boot(); play_ms(29);
        assert(!bank[0].weight && !sg_favourite()->gap[0]);
        sg_stop(); sg_print_loop(sg_current());
        for(unsigned j=0;j<64;j++)
            assert(br_part[2].step[j]==lead[j] && br_seq_synth_length[2][j]==gates[j]);
        assert(!sg_store.blocked);
    }
    puts("Independent motif banks, octave reinforcement, first chorus, callbacks and frozen REC passed");
}
