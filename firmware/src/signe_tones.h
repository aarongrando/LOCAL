/* SPDX-License-Identifier: GPL-3.0-only */
/* Each part keeps its register, articulation from the score and routing.
 * Match the level of the phrase here, leaving the player's fader alone.
 * The first sound of each trio is the default for this place. */
enum { SG_TONES=3, SG_SHAPE=32 };
/* Each end of Character has its own offsets for timbre, harmonics,
 * morph, oscillator mix and loudness. Zero harmonics travel protects
 * a DX patch, a chord or an FM tuning ratio. The bank is the centre.
 * The last two columns in each row are extra trim halfway along the
 * left and right turns. Both taper to zero at the ends and centre. */
typedef struct { int8_t timbre, harmonics, morph, mix, trim, middle; } sg_response;
/* Store only what can differ between LOCAL patches. The four
 * places set their own sends, routing, filter and polyphony. */
typedef struct {
    char name[9];
    uint8_t model, h, t, m, a, d, s, r;
    uint8_t lfo_target, lfo_rate, lfo_depth, env_target;
    int8_t env_amount;
    uint8_t env_decay, aux;
} sg_patch;
typedef struct {
    uint8_t trim;
    sg_patch bank;
    sg_response left,right;
} sg_tone;
#define SG_TONE(name,trim,model,h,t,m,aux,a,d,s,r,env,depth,time,lfo,rate,amount,lt,lh,lm,lx,lv,rt,rh,rm,rx,rv,lc,rc) \
    {trim,{name,model,h,t,m,a,d,s,r,BR_TARGET_##lfo,rate,amount, \
           BR_TARGET_##env,depth,time,aux},{lt,lh,lm,lx,lv,lc},{rt,rh,rm,rx,rv,rc}}
static const sg_tone sg_tones[SG_SCENES][3][SG_TONES]={
    [SG_PORTER]={
        {
            SG_TONE("FINGER",    87, 19, 20, 78, 89,  3,  4, 91, 28, 56,TIMBRE, 24, 68,OFF,  0,  0,-22,  4, 17, 16, 21, 16, 11,-16,  9,-10,  4,  0),
            SG_TONE("PICK",     100, 19, 21,101, 83,  2,  1, 86, 36, 46,TIMBRE, 22, 58,OFF,  0,  0,-36,-10, 21, -3,  7, 27, 11,-18, 24, -2,  1,  0),
            SG_TONE("PULSE",     69,  0, 19, 56, 62,  1,  7, 89, 81, 60,FILTER, 28, 76,COLOR, 59,  9, -9,  4,-14,  9,  7, 10,  6, 13,  9, -6,  3,  0)
        },{
            SG_TONE("TINES",     85,  3,  1, 17, 60,  1,  9,106, 21, 89,TIMBRE, 18, 63,PAN, 48, 11,-13,  0,  8,  1,-11, 34,  0,-11, 12, -3,  2,  1),
            SG_TONE("REED",      74,  0, 30, 52, 53,  4, 35, 87, 67, 76,FILTER, 15, 91,COLOR, 46,  9,-13, -9, 11, 10, -4, 21, 11, -5,  8, -4,  3,  0),
            SG_TONE("CLAV",      90,  3, 13, 39, 66,  4,  5, 86, 20, 54,TIMBRE,-19, 71,PAN, 65,  9,-24,  0, 11,  4,-16, 27,  0, -9,  8,  8,  0,  1)
        },{
            SG_TONE("WIRE",      94, 19, 25, 67, 96,  7,  8, 94, 49, 95,TIMBRE, 16, 63,PAN, 43,  8,-36, -4,  5,  4, 11, 12,  8, -6, 15,  3,  0,  1),
            SG_TONE("SAW",       83,  0, 22, 62, 20,  1,  7, 85, 78, 65,FILTER, 19, 45,TIMBRE, 45,  6,-14, -4, -3,  7, -9, 31, 13, 19, 16, -2,  2,  2),
            SG_TONE("BARK",      66,  9, 37, 19, 33, 76,  8, 95, 37, 81,TIMBRE, 32, 55,COLOR, 48,  9,-13, -6,-11, 31, -9, 28,  7, 24,-19, -9, 14, -1)
        }
    },
    [SG_SURF]={
        {
            SG_TONE("DEEP",      64, 10, 60, 12, 59,  1,  7, 98, 79, 55,TIMBRE, 38, 74,OFF,  0,  0, -4,  0,-13, 32,  1, 40,  0, 14,  7,  2,  0,  0),
            SG_TONE("RUBBER",    65,  0, 27, 40, 39,  0, 14, 92, 69, 60,TIMBRE, 47, 74,COLOR, 54, 19,-16,  5,-14, 27, 26, 24, 12, 16,  0, -9, -1, -1),
            SG_TONE("THUMB",     89,  3,  5, 27, 52,  2,  4, 91, 39, 61,TIMBRE, 29, 49,OFF,  0,  0,-18,  0, 13,  7,-10, 26,  0,-13, 13, -3,  1,  1)
        },{
            SG_TONE("TIDE",      59, 13, 27, 33, 49, 35, 54, 99, 87,103,FILTER, 15, 90,COLOR, 31, 17,-22, -3, -6,-35, 10, 28,  7, 13, 20,-10,  3, -1),
            SG_TONE("VELVET",    63,  3, 13, 34, 63,  1, 14, 99, 38,100,TIMBRE, 19, 70,PAN, 34, 11,-37,  0,-18,  4,-11, 37,  0, 21, 13,  0,  1,  0),
            SG_TONE("TAPE",      61, 13, 37, 53, 48, 26, 49, 94, 71, 99,FILTER,  7, 98,PITCH, 63,  8,-27, -8,-12,-12, -3, 22, 10, 16, 13, -3,  1,  2)
        },{
            SG_TONE("GLASS",     65,  9, 39, 10, 30,107,  8,101, 28,103,TIMBRE, 21, 71,PAN, 36,  8,-10, -3, 14,-23, 11, 39,  5, 26, 17, -8,  3,  2),
            SG_TONE("KALIMBA",  117, 19, 13, 52, 75,  6,  4, 91, 22, 89,TIMBRE, 26, 61,PAN, 56, 10,-29, -5, 15, -3,  6, 45, 12,-15, 18,-16,  5,  0),
            SG_TONE("FLUTE",     63, 10, 60, 25, 67,  0, 39, 93, 89, 89,TIMBRE, 19, 93,TIMBRE, 64,  9,-18,  0,-13, 21,  0, 30,  0, 15,  7,  3,  0,  1)
        }
    },
    [SG_WOODS]={
        {
            SG_TONE("BOW",       65, 19,  9, 28,116, 12, 46,102, 77, 83,TIMBRE, 36, 73,OFF,  0,  0, 12,  4,  3,-12, 13, 32,  9,-14,  6,-11,  5, -1),
            SG_TONE("FLOOR",     70,  3,  6, 18, 55,  0, 17, 98, 56, 89,TIMBRE, 12, 74,FILTER, 34,  8,-12,  0, 14,  3, -4, 29,  0,-12,  4, -7,  4,  0),
            SG_TONE("BELLOWS",   53,  0, 20, 33, 58,  1, 29,101, 82, 76,FILTER, 22, 79,TIMBRE, 38, 13, -9,  0, -5, 33, 11,  4, -1,-17, 24, -5, -1,  1)
        },{
            SG_TONE("ROSEWOOD",  69, 10, 60, 19, 64,  2,  3, 97, 13, 99,TIMBRE, 47, 62,COLOR, 36,  8,-16,  0, -9, -2, -7, 29,  0, 13, 11,  3,  1, -2),
            SG_TONE("FELT",      83,  3,  6, 16, 57,  1, 31, 99, 18, 92,TIMBRE,  9, 69,PAN, 33,  9,-26,  0,  9,  2, -5, 32,  0,-10, 15, -2,  0,  0),
            SG_TONE("VIOLAS",    64,  6,  0, 29, 13,  7, 80,107, 97,101,FILTER,  9,100,COLOR, 42, 12,-31,  0,-26,  3, 23, 30,  0, 22, 26,-11, -1,  0)
        },{
            SG_TONE("GUT",       85, 19, 26, 30,103,  5, 50,100, 81,110,TIMBRE, 24, 62,PAN, 42, 14,-17,  3,  3,  2,  7, 32,  7,-12,  6, -4,  3,  1),
            SG_TONE("BRONZE",    80, 20, 24, 30, 67,  3,  3, 95, 31,102,TIMBRE, 18, 47,PAN, 33, 12, -5,  0,  0, 15,  1, 29,  5,-14, 11,  6,  1,  1),
            SG_TONE("BREATH",    67, 13, 36, 24, 47,  5, 45, 91, 78, 96,FILTER, 12, 68,COLOR, 32,  9,-12, -7, -8, -5,  9, 18,  8, 15,  9,  9, -3,  0)
        }
    },
    [SG_TRAIN]={
        {
            SG_TONE("SUB",       82, 10, 60, 12, 62,  0, 14,100, 95, 60,TIMBRE, 12, 49,OFF,  0,  0, -9,  0, -4,  0,-10, 26,  0, 12,  1,  1,  0, -2),
            SG_TONE("KNOCK",     94, 10, 60, 17, 64,  0,  2, 78, 24, 42,TIMBRE, 47, 55,OFF,  0,  0,-11,  0, -9, 26, -2, 32,  0,  9, 11, -1,  1,  0),
            SG_TONE("GRIT",      71, 13, 36, 51, 28, 31, 16, 92, 83, 66,FILTER, 41, 77,COLOR, 61, 12,-24, -4,-11, 26, 22, 14, 12, -4, 11,-14, 10, -1)
        },{
            SG_TONE("PIANO",     59,  1, 60, 19, 46,  0,  9,108, 25, 97,TIMBRE, 16, 51,PAN, 54, 11,-14,  0,-10,  0, -3, 16,  0, 16,  0,  3,  1,  0),
            SG_TONE("BRASS",     79,  0, 25, 43, 19,  3, 17, 88, 59, 72,FILTER, 31, 49,COLOR, 42,  9,-10, -4, -5,  8, -8, 25, 11, 16, 14, -8,  4,  3),
            SG_TONE("STRINGS",   69, 13, 41, 38, 58, 39, 30, 99, 64, 89,FILTER, 21, 54,COLOR, 44,  9,-17, -9,-15,-11, -8, 25,  8, 14, 24, -3, -1,  4)
        },{
            SG_TONE("VOICE",     95, 15, 11, 47, 83,  0, 10,102, 53, 91,COLOR,-75, 61,TIMBRE, 50, 11,-29,  0,-29,  0, 30, 27,  0, 21,  6,-18,  6,  0),
            SG_TONE("TALKBOX",   88, 11,114, 49, 51, 27, 12, 93, 94, 81,TIMBRE,-20, 73,COLOR, 57, 11,  1,-106,-28,-24, -2, 36, 13, 19, 26,-12, -2, -2),
            SG_TONE("FOLD",      80, 13, 34, 27, 46, 22, 10, 96, 67, 81,FILTER, 31, 63,COLOR, 38, 15,-11, -9,-19, 22,  5, 29, 10, 24, 11, -9,  6, -2)
        }
    }
};
#undef SG_TONE
