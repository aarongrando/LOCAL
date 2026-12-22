/* SPDX-License-Identifier: GPL-3.0-only */
/* While a Mac recorder is settling it estimates the clock from the first
 * packets. The band entering after the hat must not slow that clock down. */
#include <assert.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>
#include "fm1_audio_rate.h"
#define HALF_FRAMES FM1_AUDIO_HALF_FRAMES
#define BR_SIGNE 1
#define FELUCCA_UAC_48K 1
#define FM1_UAC_DEVELOPMENT_DIAGNOSTICS 1
#define RING_PUBLISH() ((void)0)
static struct { unsigned config; } usb = {1};
#include "signe_uac.inc"

static void record(int rate48, double phase, int ppm, int stress)
{
    double speed = 1 + ppm * 1e-6;
    double period = HALF_FRAMES * 1000. / (FM1_AUDIO_RATE_HZ * speed);
    double rate = (rate48 ? 48. : 44.1) * speed;
    double edge = phase, commit = 1e9;
    unsigned frames = 0, sent = 0, produced = 0;
    uint32_t packet[UA_MAXF];
    int32_t audio[2 * HALF_FRAMES];
    memset(&uac, 0, sizeof uac);
    ua_w = ua_r = UINT32_MAX - 767;  /* wrap both indices in the first few blocks */
    uac.alt = uac.flowing = 1;
    uac.r48 = rate48;
    /* In milliseconds. The audio edge begins a render, the later commit
     * publishes the block, and the USB timer can run in between. */
    for (unsigned t = 0; t < 3000; t++) {
        while (edge <= t || commit <= t) {
            if (edge <= commit) {
                assert(commit == 1e9);
                uac_render_start();
                double delay = edge < 220 || (edge > 860 && edge < 1110) ? 1.7 : 4.1;
                if (stress) delay = ((int)edge % 900 < 460) ? .25 : 5.65;
                commit = edge + delay;
                edge += period;
            } else {
                for (unsigned j = 0; j < HALF_FRAMES; j++) {
                    audio[2*j] = (int)(produced++ % 32000) + 1;
                    audio[2*j+1] = -audio[2*j];
                }
                uac_tap(audio, HALF_FRAMES);
                commit = 1e9;
            }
        }
        unsigned ready = uac.go;
        unsigned n = uac_packet(packet);
        assert(n >= (rate48 ? 47u : 43u) && n <= (rate48 ? 49u : 46u));
        assert(!uac.underruns && !uac.overruns);
        if (!rate48 && ready) {
            for (unsigned j = 0; j < n; j++, sent++) {
                int v = sent < UA_PRIME ? 0 : (int)((sent - UA_PRIME) % 32000) + 1;
                assert((int16_t)packet[j] == v && (int16_t)(packet[j] >> 16) == -v);
            }
        }
        frames += n;
        double delta = frames - (t + 1) * rate;
        assert(delta > -56 && delta < 56);
    }
}

int main(void)
{
    for (unsigned i = 0; i < 2; i++)
        for (unsigned j = 0; j < 10; j++)
            for (int skew = -1000; skew <= 1000; skew += 1000)
                for (unsigned stress = 0; stress < 2; stress++)
                    record(i, j * .1, skew, stress);
    /* Rate changes must prime again. A stale edge cannot override a
     * near-empty or near-full ring in the middle of a long render. */
    uint32_t packet[UA_MAXF];
    uac.r48 = 0;
    assert(uac_packet(packet) <= 45 && !packet[0]);
    uac_render_start();
    assert(uac.edge == UA_PRIME && ua_w - ua_r == UA_PRIME);
    uac.r48 = 1;
    uac_render_start();
    assert(uac.edge == UA_PRIME48 && ua_w - ua_r == UA_PRIME48);
    uac.edge = 512;
    ua_w = ua_r + 49;
    assert(uac_packet(packet) == 47);
    uac.edge = 100;
    ua_w = ua_r + 780;
    assert(uac_packet(packet) == 49);
    uac.flowing = 0;
    uac_render_start();
    assert(!uac.go && !uac.feed);
    puts("Local USB audio clock, packet sizes, samples and ring bounds passed");
    return 0;
}
