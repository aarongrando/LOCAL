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
            SG_TONE("FINGER",    83, 19, 20, 78, 89,  3,  4, 91, 28, 56,TIMBRE, 24, 68,OFF,  0,  0,-22,  4, 17, 16, 21, 16, 11,-16,  9,-10,  1, -1),
            SG_TONE("PICK",      89,  3,  5, 36, 52,  2,  1, 85, 31, 44,TIMBRE, 37, 54,OFF,  0,  0,-22,  0, -9,  0,  4, 25,  0, 13,  8, 17,  0,  0),
            SG_TONE("PULSE",     62,  0, 19, 56, 62,  1,  7, 89, 81, 60,FILTER, 27, 76,COLOR, 59,  9, -9,  4,-14,  9, 12, 10,  6, 13,  9, -3,  0, -1)
        },{
            SG_TONE("TINES",     76,  3,  1, 17, 60,  1,  9,106, 21, 89,TIMBRE, 18, 63,PAN, 48, 11,-13,  0,  8,  1,  0, 34,  0,-11, 12,  1,  1,  3),
            SG_TONE("REED",      66,  0, 30, 52, 53,  4, 35, 87, 67, 76,FILTER, 15, 91,COLOR, 46,  9,-13, -9, 11, 10, -2, 21, 11, -5,  8, -5,  0, -2),
            SG_TONE("CLAV",      77,  3, 13, 39, 66,  4,  5, 86, 20, 54,TIMBRE,-19, 71,PAN, 65,  9,-24,  0, 11,  4,-11, 27,  0, -9,  8,  4, -1,  1)
        },{
            SG_TONE("WIRE",      86, 19, 25, 73, 96,  7,  8, 94, 49, 95,TIMBRE, 16, 63,PAN, 43,  8,-36, -4,  5,  4, 16, 12,  8, -6, 15,  5,  0,  0),
            SG_TONE("SAW",       86,  0, 23, 82, 26,  5,  7, 85, 78, 65,FILTER,  4, 63,TIMBRE, 45,  6,-20,  2, -4,  7,  1, 22, 16, 12, 16, -3,  1,  1),
            SG_TONE("BARK",      72,  9, 41, 46, 69, 39,  8, 95, 37, 81,TIMBRE, 20, 59,COLOR, 48,  9,-18, -6,-11, 31, 44, 18,  3, 12,-19,-10, -6,  0)
        }
    },
    [SG_SURF]={
        {
            SG_TONE("DEEP",      62, 10, 60, 12, 59,  1,  7, 98, 79, 55,TIMBRE, 38, 74,OFF,  0,  0, -4,  0,-13, 32,  9, 40,  0, 14,  7,  9,  0,  4),
            SG_TONE("RUBBER",    59,  0, 27, 40, 39,  0, 14, 92, 69, 60,TIMBRE, 47, 74,COLOR, 54, 19,-16,  5,-14, 27, 28, 24, 12, 16,  0, -7, -2, -2),
            SG_TONE("THUMB",     76,  3,  5, 27, 52,  2,  4, 91, 39, 61,TIMBRE, 29, 49,OFF,  0,  0,-18,  0, 13,  7,  1, 26,  0,-13, 13, -2,  0, -1)
        },{
            SG_TONE("TIDE",      55,  6,  0, 63, 34, 26, 62,102, 92,103,OFF,  0, 90,PAN, 31, 12,-18,  0,-14,-15, 22, 21,  0, 24, 14, -8,  1,  0),
            SG_TONE("VELVET",    67,  3,  6, 30, 66,  2,  7, 99, 33, 96,TIMBRE, 17, 52,PAN, 34, 11,-22,  0,-15,  3,  5, 25,  0, 10, 10, 12,  0,  0),
            SG_TONE("TAPE",      71,  0, 27, 82, 84,  5, 11, 87, 48, 80,TIMBRE, 12, 56,PITCH, 48,  6,-14,  3,-20, -9,-11, 18, 13, 15, 16,  7, -2,  7)
        },{
            SG_TONE("GLASS",     62, 10,104, 35, 65,  0,  2,104, 23,105,TIMBRE, 39, 61,PAN, 36,  8,-14,  0, -9,  0, -2, 17,  0, 11, 15, 11,  1,  2),
            SG_TONE("KALIMBA",  100, 19, 13, 72, 75,  3,  4, 91, 22, 89,TIMBRE, 28, 54,PAN, 56, 10,-34, -5, 15, -3, 15, 30, 12,-15, 18, -4,  2,  1),
            SG_TONE("FLUTE",     65, 10, 60, 37, 97,  0, 36, 93, 89, 89,TIMBRE, 18, 66,TIMBRE, 64,  7,-15,  0,-13, 21,  1, 19,  0,  9,  7, 10, -1,  1)
        }
    },
    [SG_WOODS]={
        {
            SG_TONE("BOW",       62, 19,  9, 28,116, 12, 46,102, 77, 83,TIMBRE, 36, 73,OFF,  0,  0, 12,  4,  3,-12, 10, 32,  9,-14,  6,-10,  2, -1),
            SG_TONE("FLOOR",     64,  3,  6, 18, 55,  0, 17, 98, 56, 89,TIMBRE, 12, 74,FILTER, 34,  8,-12,  0, 14,  3,  2, 29,  0,-12,  4, -2,  2, -2),
            SG_TONE("BELLOWS",   45,  0, 20, 42, 58,  1, 29,101, 82, 76,FILTER, 22, 79,TIMBRE, 38,  8, -9,  0, -5, 33,  8,  4, -1,-17, 24,  0,  1,  1)
        },{
            SG_TONE("ROSEWOOD",  68, 10, 60, 24, 83,  2,  3, 97, 13, 99,TIMBRE, 54, 61,COLOR, 36,  8,-16,  0, -9, -2,  2, 29,  0, 13, 11, 18,  0, -5),
            SG_TONE("FELT",      77,  3,  6, 16, 57,  1, 31, 99, 18, 92,TIMBRE,  9, 69,PAN, 33,  9,-26,  0,  9,  2,  1, 32,  0,-10, 15,  6,  2, -4),
            SG_TONE("VIOLAS",    63,  6,  0, 33, 13,  7, 80,107, 97,101,FILTER,  9,100,COLOR, 42, 12,-31,  0,-26,  3, 22, 30,  0, 22, 26,-11, -1,  0)
        },{
            SG_TONE("GUT",       80, 19, 26, 46,103,  5, 50,100, 81,110,TIMBRE, 28, 62,PAN, 42, 14,-17,  3,  3,  2,  9, 32,  7,-12,  6, -5,  2, -1),
            SG_TONE("BRONZE",    78, 20, 24, 32, 67,  3,  3, 95, 31,102,TIMBRE, 18, 47,PAN, 33, 12, -5,  0,  0, 15,  1, 29,  5,-14, 11,  7,  1, -1),
            SG_TONE("BREATH",    65, 13, 36, 29, 47,  5, 45, 91, 78, 96,FILTER,  7, 68,COLOR, 32,  9,-12, -7, -8, -5,  6, 18,  8, 15,  9,  8, -1, -2)
        }
    },
    [SG_TRAIN]={
        {
            SG_TONE("SUB",       77, 10, 60, 16, 62,  0, 14,100, 95, 60,TIMBRE, 19, 49,OFF,  0,  0,-13,  0, -4,  0, -8, 22,  0, 12,  1, -2,  0, -1),
            SG_TONE("KNOCK",     84, 10, 60, 17, 64,  0,  2, 78, 24, 42,TIMBRE, 47, 55,OFF,  0,  0,-11,  0, -9, 26, 15, 32,  0,  9, 11,  5, -2, -4),
            SG_TONE("GRIT",      63, 13, 36, 51, 28, 31, 16, 92, 83, 66,FILTER, 20, 77,COLOR, 61, 12,-24, -4,-11, 26, 30, 14, 12, -4, 11, -8, -3,  0)
        },{
            SG_TONE("PIANO",     68,  1, 60, 32, 49,  0,  9,108, 25, 97,TIMBRE, 18, 62,PAN, 54, 11,-17,  0,-10,  0,-10, 12,  0, 16,  0, -2, -1,  0),
            SG_TONE("BRASS",     73,  0, 26, 78, 24,  3, 17, 88, 59, 72,FILTER,  6, 49,COLOR, 42,  9,-18, -4, -5,  8,  8, 16, 11, 16, 14, -7,  2, -1),
            SG_TONE("STRINGS",   69, 13, 41, 45, 56, 26, 30, 99, 64, 89,FILTER,  6, 54,COLOR, 44,  9,-17, -9,-15,-11,  2, 25,  8, 14, 24, -4, -5,  2)
        },{
            SG_TONE("VOICE",    103, 15, 11, 45, 60,  0, 10,102, 53, 91,COLOR, 12, 61,TIMBRE, 50, 11,-29,  0,-28,  0, 23, 25,  0, 22,  0,-11,  7,  1),
            SG_TONE("TALKBOX",   90, 11,114, 51, 51, 27, 12, 93, 94, 81,TIMBRE,-20, 73,COLOR, 57, 11,  1,-106,-28,-24,  2, 36, 13, 19, 26, -8, -4,  0),
            SG_TONE("FOLD",      78, 13, 34, 45, 49, 15, 10, 96, 67, 81,FILTER,  5, 63,COLOR, 38, 15,-11, -9,-19, 22, 11, 29, 10, 24, 11, -6,  2,  1)
        }
    }
};
#undef SG_TONE
