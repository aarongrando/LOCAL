/* SPDX-License-Identifier: GPL-3.0-only */
#include <cassert>
#include <cstdint>
#include <cstdio>
#include <initializer_list>
#include "plaits_c_api.h"
#include "plaits/resources.h"

// Only the compact LOCAL bank dedicates model 1 to a main-output patch.
// A request for the next sound can first consume a few of Piano's samples.
static void check_piano_tail() {
    alignas(8) uint8_t a[PLAITS_STATE_BYTES], b[PLAITS_STATE_BYTES];
    int16_t dry[256], next[256];
    for (int blocks=1; blocks<=3; ++blocks) {
        plaits_state_init(a, 17);
        plaits_state_init(b, 17);
        for (uint8_t* s : {a,b}) plaits_note_on(s, 1, 63*128, 8256, 12643, 15481, 110);
        for (int k=0; k<blocks; ++k) {
            plaits_render(a, 1, 63*128, 8256, 12643, 15481, 0, dry, 256);
            plaits_render(b, 1, 63*128, 8256, 12643, 15481, 0, next, 256);
            for (int i=0; i<256; ++i) assert(dry[i]==next[i]);
        }
        // Strings at centre. The converter gives a silent AUX a bias of +1.
        const int mix=(26*32767+63)/127;
        plaits_render(a, 1, 63*128, 8256, 12643, 15481, 0, dry, 256);
        plaits_render(b, 13, 63*128, 15000, 16000, 17000, mix, next, 256);
        const int queued=(12-(blocks*256)%12)%12;
        int arrived=0;
        for (int i=0; i<256; ++i) {
            if (i<queued) assert(next[i] == ((dry[i]*(32767-mix)+mix)>>15));
            else arrived |= dry[i] != next[i];
        }
        assert(arrived && plaits_active_engine(b)==13);
    }
}

// Switch the same state through LOCAL's engines and back. An omitted
// engine would still make sound through the fallback, so check both.
int main() {
    assert(fm1_plaits_waves_init(nullptr));
    check_piano_tail();
    alignas(8) uint8_t state[PLAITS_STATE_BYTES];
    plaits_state_init(state, 17);
    const unsigned bank[] = {9, 3, 15, 20, 13, 19, 10, 11, 1, 6, 23, 22, 0, 13, 3};
    for (auto model : bank) {
        plaits_note_on(state, model, 57*128, 15000, 16000, 17000, 105);
        int16_t x[256];
        int peak = 0;
        for (unsigned i=0; i<20; ++i) {
            plaits_render(state, model, 57*128, 15000, 16000, 17000, 6000, x, 256);
            for (int v : x) if (v > peak) peak = v;
        }
        assert(plaits_active_engine(state) == int(model));
        assert(peak > 100);
    }
    plaits_note_on(state, 12, 57*128, 0, 0, 0, 100);
    int16_t x[256];
    plaits_render(state, 12, 57*128, 0, 0, 0, 0, x, 256);
    assert(plaits_active_engine(state) == 0);
    puts("LOCAL engine changes, output and fallback passed");
}
