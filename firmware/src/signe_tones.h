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
            SG_TONE("PICK",      94, 19, 21,101, 83,  2,  1, 86, 36, 46,TIMBRE, 22, 58,OFF,  0,  0,-36,-10, 21, -3, 15, 27, 11,-18, 24, -2, -2, -1),
            SG_TONE("PULSE",     62,  0, 19, 56, 62,  1,  7, 89, 81, 60,FILTER, 28, 76,COLOR, 59,  9, -9,  4,-14,  9, 12, 10,  6, 13,  9, -3,  0, -1)
        },{
            SG_TONE("TINES",     76,  3,  1, 17, 60,  1,  9,106, 21, 89,TIMBRE, 18, 63,PAN, 48, 11,-13,  0,  8,  1,  0, 34,  0,-11, 12,  1,  1,  3),
            SG_TONE("REED",      66,  0, 30, 52, 53,  4, 35, 87, 67, 76,FILTER, 15, 91,COLOR, 46,  9,-13, -9, 11, 10, -2, 21, 11, -5,  8, -5,  0, -2),
            SG_TONE("CLAV",      77,  3, 13, 39, 66,  4,  5, 86, 20, 54,TIMBRE,-19, 71,PAN, 65,  9,-24,  0, 11,  4,-11, 27,  0, -9,  8,  4, -1,  1)
        },{
            SG_TONE("WIRE",      85, 19, 25, 67, 96,  7,  8, 94, 49, 95,TIMBRE, 16, 63,PAN, 43,  8,-36, -4,  5,  4, 14, 12,  8, -6, 15,  6, -2,  0),
            SG_TONE("SAW",       77,  0, 22, 62, 20,  1,  7, 85, 78, 65,FILTER, 19, 45,TIMBRE, 45,  6,-14, -4, -3,  7, -3, 31, 13, 19, 16, -5,  2,  1),
            SG_TONE("BARK",      65,  9, 37, 19, 33, 76,  8, 95, 37, 81,TIMBRE, 32, 55,COLOR, 48,  9,-13, -6,-11, 31, -8, 28,  7, 24,-19, -9,  8,  0)
        }
    },
    [SG_SURF]={
        {
            SG_TONE("DEEP",      62, 10, 60, 12, 59,  1,  7, 98, 79, 55,TIMBRE, 38, 74,OFF,  0,  0, -4,  0,-13, 32,  9, 40,  0, 14,  7,  9,  0,  4),
            SG_TONE("RUBBER",    59,  0, 27, 40, 39,  0, 14, 92, 69, 60,TIMBRE, 47, 74,COLOR, 54, 19,-16,  5,-14, 27, 28, 24, 12, 16,  0, -7, -2, -2),
            SG_TONE("THUMB",     76,  3,  5, 27, 52,  2,  4, 91, 39, 61,TIMBRE, 29, 49,OFF,  0,  0,-18,  0, 13,  7,  1, 26,  0,-13, 13, -2,  0, -1)
        },{
            SG_TONE("TIDE",      64, 13, 27, 33, 49, 35, 54, 99, 87,103,FILTER, 15, 90,COLOR, 31, 17,-22, -3, -6,-35, 11, 28,  7, 13, 20, -8,  3,  0),
            SG_TONE("VELVET",    59,  3, 13, 34, 63,  1, 14, 99, 38,100,TIMBRE, 19, 70,PAN, 34, 11,-37,  0,-18,  4, -2, 37,  0, 21, 13,  4,  0,  0),
            SG_TONE("TAPE",      62, 13, 37, 53, 48, 26, 49, 94, 71, 99,FILTER,  7, 98,PITCH, 63,  8,-27, -8,-12,-12, -2, 22, 10, 16, 13, -4,  4,  4)
        },{
            SG_TONE("GLASS",     56,  9, 39, 10, 30,107,  8,101, 28,103,TIMBRE, 21, 71,PAN, 36,  8,-10, -3, 14,-23, 15, 39,  5, 26, 17, -2, -1,  4),
            SG_TONE("KALIMBA",  109, 19, 13, 52, 75,  6,  4, 91, 22, 89,TIMBRE, 26, 61,PAN, 56, 10,-29, -5, 15, -3, 14, 45, 12,-15, 18, -7,  3,  1),
            SG_TONE("FLUTE",     65, 10, 60, 25, 67,  0, 39, 93, 89, 89,TIMBRE, 19, 93,TIMBRE, 64,  9,-18,  0,-13, 21,  3, 30,  0, 15,  7,  1,  3,  1)
        }
    },
    [SG_WOODS]={
        {
            SG_TONE("BOW",       63, 19,  9, 28,116, 12, 46,102, 77, 83,TIMBRE, 36, 73,OFF,  0,  0, 12,  4,  3,-12, 16, 32,  9,-14,  6,-10,  4, -2),
            SG_TONE("FLOOR",     64,  3,  6, 18, 55,  0, 17, 98, 56, 89,TIMBRE, 12, 74,FILTER, 34,  8,-12,  0, 14,  3,  5, 29,  0,-12,  4, -2,  1, -3),
            SG_TONE("BELLOWS",   46,  0, 20, 33, 58,  1, 29,101, 82, 76,FILTER, 22, 79,TIMBRE, 38, 13, -9,  0, -5, 33, 17,  4, -1,-17, 24, -1, -1, -1)
        },{
            SG_TONE("ROSEWOOD",  70, 10, 60, 19, 64,  2,  3, 97, 13, 99,TIMBRE, 47, 62,COLOR, 36,  8,-16,  0, -9, -2, -2, 29,  0, 13, 11,  6,  1,  4),
            SG_TONE("FELT",      78,  3,  6, 16, 57,  1, 31, 99, 18, 92,TIMBRE,  9, 69,PAN, 33,  9,-26,  0,  9,  2, -3, 32,  0,-10, 15,  2,  1, -4),
            SG_TONE("VIOLAS",    64,  6,  0, 29, 13,  7, 80,107, 97,101,FILTER,  9,100,COLOR, 42, 12,-31,  0,-26,  3, 19, 30,  0, 22, 26,-11, -1,  0)
        },{
            SG_TONE("GUT",       85, 19, 26, 30,103,  5, 50,100, 81,110,TIMBRE, 24, 62,PAN, 42, 14,-17,  3,  3,  2,  2, 32,  7,-12,  6, -6,  3,  1),
            SG_TONE("BRONZE",    81, 20, 24, 30, 67,  3,  3, 95, 31,102,TIMBRE, 18, 47,PAN, 33, 12, -5,  0,  0, 15,  2, 29,  5,-14, 11,  5,  1,  0),
            SG_TONE("BREATH",    68, 13, 36, 24, 47,  5, 45, 91, 78, 96,FILTER, 12, 68,COLOR, 32,  9,-12, -7, -8, -5, 10, 18,  8, 15,  9,  5, -5, -1)
        }
    },
    [SG_TRAIN]={
        {
            SG_TONE("SUB",       78, 10, 60, 12, 62,  0, 14,100, 95, 60,TIMBRE, 12, 49,OFF,  0,  0, -9,  0, -4,  0, -9, 26,  0, 12,  1, -2,  0, -1),
            SG_TONE("KNOCK",     84, 10, 60, 17, 64,  0,  2, 78, 24, 42,TIMBRE, 47, 55,OFF,  0,  0,-11,  0, -9, 26, 15, 32,  0,  9, 11,  5, -2, -4),
            SG_TONE("GRIT",      63, 13, 36, 51, 28, 31, 16, 92, 83, 66,FILTER, 41, 77,COLOR, 61, 12,-24, -4,-11, 26, 28, 14, 12, -4, 11, -8, -3,  0)
        },{
            SG_TONE("PIANO",     62,  1, 60, 19, 46,  0,  9,108, 25, 97,TIMBRE, 16, 51,PAN, 54, 11,-14,  0,-10,  0,  1, 16,  0, 16,  0,  8,  0, -1),
            SG_TONE("BRASS",     72,  0, 25, 43, 19,  3, 17, 88, 59, 72,FILTER, 31, 49,COLOR, 42,  9,-10, -4, -5,  8,  2, 25, 11, 16, 14, -5,  1,  0),
            SG_TONE("STRINGS",   72, 13, 41, 38, 58, 39, 30, 99, 64, 89,FILTER, 21, 54,COLOR, 44,  9,-17, -9,-15,-11, -2, 25,  8, 14, 24, -4, -2,  1)
        },{
            SG_TONE("VOICE",     95, 15, 11, 47, 83,  0, 10,102, 53, 91,COLOR,-75, 61,TIMBRE, 50, 11,-29,  0,-29,  0, 28, 27,  0, 21,  6,-18,  3, -3),
            SG_TONE("TALKBOX",   90, 11,114, 49, 51, 27, 12, 93, 94, 81,TIMBRE,-20, 73,COLOR, 57, 11,  1,-106,-28,-24,  1, 36, 13, 19, 26, -8, -3,  2),
            SG_TONE("FOLD",      77, 13, 34, 27, 46, 22, 10, 96, 67, 81,FILTER, 31, 63,COLOR, 38, 15,-11, -9,-19, 22,  9, 29, 10, 24, 11, -7,  5, -1)
        }
    }
};
#undef SG_TONE
