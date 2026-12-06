/* PLAY's CLOCK and the FX sends, on the core alone. Run by tests/run_tests.sh.
 *
 *   CLOCK IN    the loop follows an outside clock's tempo and its start and stop, its pulses stamped as they
 *               came but handed over a frame late, as the main loop reads them; without pulses, h1's own tempo.
 *               A continue starts where a song position put it, or where the stop left it; the steps too
 *   CLOCK OUT   a start, a pulse every 24th of a beat at the frame it is due, a stop; the notes at their frame
 *               between the pulses, none sent at the render
 *   sends       a layer keeps its own ECHO when another instrument is in hand; TIME is everyone's */
#include <math.h>
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"

static uint32_t frames, ms;
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static uint32_t now(void) { return frames; }
static int32_t out[512];
static double energy;

static void render(uint32_t n)
{
    uint32_t i;
    h1_render(out, n);
    for (i = 0; i < 2 * n; i++)
        energy += (double)out[i] * (double)out[i] * 1e-12;
    frames += n;
    if (frames / 750u != (frames - n) / 750u)
        h1_frame(ms += 17);
}
static void go(int msec)
{
    uint32_t end = frames + (uint32_t)msec * 441u / 10u;
    while (frames < end)
        render(256);
}
static void tap(int b) { h1_button(b, 1); go(40); h1_button(b, 0); go(40); }
static void note(int key, int msec) { h1_key(key, 1); go(msec); h1_key(key, 0); go(60); }
static void inst(int i) { h1_encoder(H1_ENC_PRESET, i - h1_instrument()); go(600); }

static uint32_t loop_ticks(void)
{
    uint32_t n;
    const uint8_t *p = (const uint8_t *)h1_loop(&n);
    return (uint32_t)p[8] | (uint32_t)p[9] << 8;
}
static f32 pos(void)
{
    SeqInfo si;
    eng_seq_info(&si);
    return si.loop_pos * (f32)loop_ticks();
}

/* n pulses at bpm, from the next whole block on: each stamped when it was due, and handed over once the
 * renders have passed it (bunched, as the main loop reads them a frame at a time) */
static f32 pulse_t;
static void pulses(int n, f32 bpm, int start)
{
    f32 per = 44100.0f * 60.0f / (bpm * 24.0f);
    if (start) {
        h1_midi_clock(0xFA, frames);
        pulse_t = (f32)frames + per * 0.5f;
    }
    while (n-- > 0) {
        while ((f32)frames < pulse_t + 700.0f)   /* (about two blocks late) */
            render(256);
        h1_midi_clock(0xF8, (uint32_t)pulse_t);
        pulse_t += per;
    }
}

static struct { uint8_t st, d1; uint32_t at; } sent[4096];
static int nsent, direct;
static void clock_out(uint8_t status, uint8_t d1, uint8_t d2, uint32_t frame)
{
    (void)d2;
    if (nsent < 4096) {
        sent[nsent].st = status;
        sent[nsent].d1 = d1;
        sent[nsent++].at = frames + frame;
    }
}
static void midi_out(uint8_t status, uint8_t d1, uint8_t d2)
{
    (void)d1; (void)d2;
    if ((status & 0xE0u) == 0x80u)
        direct++;
}
static void cont(uint32_t sixteenths, int spp)  /* a song position (or none), a continue and its first pulse */
{
    f32 per = 44100.0f * 60.0f / (140.0f * 24.0f);
    if (spp)
        h1_midi_song_pos(sixteenths);
    h1_midi_clock(0xFB, frames);
    pulse_t = (f32)frames + per * 0.5f;
    pulses(1, 140.0f, 0);
}

enum { COZY, ORBIT, KOI, HAUNT, TIDE, PIP, BONK };

int main(void)
{
    f32 p, want;
    int i;
    h1_init(44100);
    h1_clock_source(now, 44100);
    h1_clock_out(clock_out);
    h1_midi_out(midi_out);
    go(300);
    st.seq[6] = 1;                               /* LAYERS on */
    st.seq[3] = 0;
    st.seq[1] = 1;                               /* BARS 2 */
    st.glo[0] = 112;

    inst(BONK);
    tap(H1_BTN_REC);
    note(0, 100);
    go(5000);
    tap(H1_BTN_REC);
    go(200);
    tap(H1_BTN_PLAY);                            /* stopped */
    go(200);
    CHECK(loop_ticks() == 768u, "a 2-bar loop");

    /* ---- CLOCK IN ---- */
    opt[OPT_CLOCK] = CLOCK_IN;
    pulses(1, 140.0f, 1);                        /* a start, and its first pulse: the loop at 0 */
    pulses(96, 140.0f, 0);                       /* a bar on */
    p = pos();
    want = 4.0f * 96.0f + 4.0f * 700.0f / (44100.0f * 60.0f / (140.0f * 24.0f));
    CHECK(fabsf(p - want) < 3.0f, "CLOCK IN: a bar of 140 BPM pulses, the loop a bar on");
    if (fabsf(p - want) >= 3.0f) printf("  at %.2f ticks, the pulses say %.2f\n", p, want);
    for (i = 0; i < 40; i++)                     /* twenty bars, then where the pulses say, not where 112 would */
        pulses(48, 140.0f, 0);
    p = pos();
    want = fmodf(4.0f * (96.0f + 1920.0f) + 4.0f * 700.0f / (44100.0f * 60.0f / (140.0f * 24.0f)), 768.0f);
    CHECK(fabsf(p - want) < 3.0f, "twenty bars on, still on the pulses");
    if (fabsf(p - want) >= 3.0f) printf("  at %.2f ticks, the pulses say %.2f\n", p, want);
    for (i = 0; i < 20; i++)                     /* the tempo changes: followed */
        pulses(48, 90.0f, 0);
    p = pos();
    pulses(96, 90.0f, 0);
    CHECK(fabsf(fmodf(pos() - p + 768.0f, 768.0f) - 384.0f) < 3.0f, "90 BPM: a bar of pulses, a bar on");
    h1_midi_clock(0xFC, frames);
    go(100);
    CHECK(eng_loop_quiet(), "a stop stops the loop");
    pulses(1, 120.0f, 1);
    go(5);
    CHECK(!eng_loop_quiet() && pos() < 8.0f, "a start plays it from the top");
    p = pos();
    go(1000);                                    /* the pulses stop: h1's own tempo again */
    CHECK(pos() > p + 100.0f, "no pulses: the loop goes on at its own tempo");
    tap(H1_BTN_PLAY);
    go(200);

    /* a song position, then continue: from there (40 16ths, 960 ticks: 192 into the 768-tick loop) */
    cont(40, 1);
    p = pos();
    CHECK(p >= 191.0f && p < 200.0f, "F2 40, FB: the loop from 192 ticks");
    if (p < 191.0f || p >= 200.0f) printf("  at %.2f ticks, want 192\n", p);
    pulses(47, 140.0f, 0);
    h1_midi_clock(0xFC, frames);
    go(100);
    cont(0, 0);                                  /* FB alone: on from where the stop left it, 48 pulses on */
    p = pos();
    CHECK(p >= 383.0f && p < 392.0f, "FB with no song position: from where it stopped");
    if (p < 383.0f || p >= 392.0f) printf("  at %.2f ticks, want 384\n", p);
    h1_midi_clock(0xFC, frames);
    go(100);
    pulses(1, 140.0f, 1);
    go(5);
    CHECK(pos() < 8.0f, "FA: from the top again");
    h1_midi_clock(0xFC, frames);
    go(100);
    {                                            /* the steps: 1/16 a step, so 16th 5 is step 5 */
        SeqInfo si;
        uint8_t swing = st.glo[1];
        st.glo[1] = 0;
        st.seq[0] = SEQ_STEP;
        st.seq[4] = 1;
        cont(5, 1);
        eng_seq_info(&si);
        CHECK(si.playing && si.at == 5, "the steps: F2 5, FB: from step 5");
        if (si.at != 5) printf("  at step %d\n", si.at);
        h1_midi_clock(0xFC, frames);
        go(100);
        st.seq[0] = SEQ_LOOP;
        st.glo[1] = swing;
    }

    /* ---- CLOCK OUT ---- */
    opt[OPT_CLOCK] = CLOCK_OUT;
    nsent = direct = 0;
    go(500);
    CHECK(nsent >= 21 && nsent <= 23 && sent[0].st == 0xF8, "CLOCK OUT: pulses while stopped, 22 in half a second at 112");
    nsent = 0;
    tap(H1_BTN_PLAY);
    go(5000);
    {
        int fa = -1, n8 = 0, bad = 0;
        uint32_t last = 0;
        f32 per = 44100.0f * 60.0f / (112.0f * 24.0f);
        for (i = 0; i < nsent; i++) {
            if (sent[i].st == 0xFA && fa < 0)
                fa = i;
            if (sent[i].st == 0xF8 && fa >= 0) {
                if (n8 && fabsf((f32)(sent[i].at - last) - per) > CTRL + 1)
                    bad++;
                last = sent[i].at;
                n8++;
            }
        }
        CHECK(fa >= 0 && fa + 1 < nsent && sent[fa + 1].st == 0xF8 && sent[fa + 1].at == sent[fa].at,
              "PLAY: a start, and a pulse with it");
        CHECK(n8 > 80 && !bad, "the pulses at 112 BPM, each within a control block of its time");
    }
    {                                            /* the loop's note: as far from the start as, a pass on, from the 192nd pulse */
        int fa = -1, on1 = -1, on2 = -1, n8 = 0, at192 = -1;
        int32_t d1 = 0, d2 = 0;
        for (i = 0; i < nsent; i++) {
            if (sent[i].st == 0xFA && fa < 0)
                fa = i;
            if (fa < 0)
                continue;
            if (sent[i].st == 0xF8 && n8++ == 192)
                at192 = i;
            if ((sent[i].st & 0xF0) == 0x90 && on1 < 0)
                on1 = i;
            else if ((sent[i].st & 0xF0) == 0x90 && on2 < 0 && at192 >= 0)
                on2 = i;
        }
        if (on1 >= 0 && on2 >= 0) {
            d1 = (int32_t)(sent[on1].at - sent[fa].at);
            d2 = (int32_t)(sent[on2].at - sent[at192].at);
        }
        CHECK(on1 >= 0 && on2 >= 0 && d1 - d2 <= CTRL && d2 - d1 <= CTRL,
              "CLOCK OUT: the loop's note in the same place among the pulses each pass");
        if (d1 - d2 > CTRL || d2 - d1 > CTRL) printf("  %d frames after the start, %d after the 192nd pulse\n", (int)d1, (int)d2);
        CHECK(direct == 0, "and none sent at the render");
    }
    nsent = 0;
    tap(H1_BTN_PLAY);
    go(100);
    for (i = 0; i < nsent && sent[i].st != 0xFC; i++)
        ;
    CHECK(i < nsent, "PLAY again: a stop");
    opt[OPT_CLOCK] = CLOCK_OFF;
    direct = 0;
    tap(H1_BTN_PLAY);
    go(4000);
    CHECK(direct > 0, "CLOCK OUT off: the notes at the render, as before");
    tap(H1_BTN_PLAY);
    go(200);

    /* ---- sends: BONK's layer keeps its ECHO under KOI ---- */
    {
        double wet, dry;
        st.ip[BONK].fx[0] = 80;
        st.ip[BONK].fx[2] = 0;
        st.ip[KOI].fx[0] = 0;
        st.ip[KOI].fx[2] = 0;
        inst(KOI);
        tap(H1_BTN_PLAY);
        go(600);
        energy = 0.0;
        go(8229);                                /* (two passes of the loop: 768 ticks at 112 BPM) */
        wet = energy;
        st.ip[BONK].fx[0] = 0;
        go(3000);
        energy = 0.0;
        go(8229);
        dry = energy;
        CHECK(wet > dry * 1.5, "a layer's echo is its own instrument's ECHO, not the one in hand's");
        if (!(wet > dry * 1.5)) printf("  with BONK's ECHO %.3g, without %.3g\n", wet, dry);
        tap(H1_BTN_PLAY);
    }

    printf("clock: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
