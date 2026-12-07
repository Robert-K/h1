/* LFO SYNC, on the core alone. Run by tests/run_tests.sh.
 *
 *   hold LFO     SYNC, KEY and FREE, RATE to the note length nearest in speed at the tempo, and back to about the speed
 *   the phase    from the top as the sequencer starts, a cycle a note length at the tempo, and twice as long at
 *                half the tempo; going on at the tempo when stopped
 *   saved        with the state */
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"

static uint32_t frames, ms;
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static void go(int msec)
{
    static int32_t out[512];
    uint32_t end = frames + (uint32_t)msec * 441u / 10u;
    while (frames < end) {
        h1_render(out, 256);
        frames += 256;
        if (frames / 750u != (frames - 256) / 750u)
            h1_frame(ms += 17);
    }
}
static f32 phase(void)
{
    static Vis v;
    eng_snapshot(&v);
    return v.lfo_ph;
}
static f32 cyc_off(f32 a, f32 want)                 /* how far a phase is from another, round the cycle */
{
    f32 d = a - want;
    d -= (f32)(int)d;
    if (d < 0.0f) d += 1.0f;
    return d > 0.5f ? 1.0f - d : d;
}

int main(void)
{
    const char *text;
    uint8_t *rate;
    f32 p;
    h1_init(44100);
    go(300);
    rate = &st.ip[st.inst].lfo[1];
    st.glo[0] = 120;
    st.ip[st.inst].lfo[0] = 0;
    *rate = 50;                                  /* about 1.13 Hz */

    h1_button(H1_BTN_LFO, 1);
    go(800);
    h1_button(H1_BTN_LFO, 0);
    go(100);
    CHECK(h1_page() == PG_LFO, "hold LFO: its page");
    CHECK(*rate == LFO_SYNC + 4, "SYNC: RATE 1/2, nearest 1.13 Hz at 120");
    h1_control(H1_ENC_K2, 0, 0, 0, &text);
    CHECK(!strcmp(text, "1/2"), "RATE says 1/2");
    h1_encoder(H1_ENC_K2, 3);
    go(100);
    CHECK(*rate == LFO_SYNC + 7, "three on: 1/4");

    /* the steps from the top: 1/4 at 120 is half a second */
    st.seq[0] = SEQ_STEP;
    h1_button(H1_BTN_PLAY, 1);
    go(20);
    h1_button(H1_BTN_PLAY, 0);
    go(230);
    p = phase();
    CHECK(cyc_off(p, 0.5f) < 0.05f, "a quarter second from the start: half a cycle");
    if (cyc_off(p, 0.5f) >= 0.05f) printf("  at %.3f\n", p);
    go(2000);
    p = phase();
    CHECK(cyc_off(p, 0.5f) < 0.05f, "two seconds on: on the beat still");
    st.glo[0] = 60;
    go(250);
    CHECK(cyc_off(phase(), 0.75f) < 0.05f, "at 60 a cycle is a second: a quarter of it more");
    h1_button(H1_BTN_PLAY, 1);
    go(20);
    h1_button(H1_BTN_PLAY, 0);
    p = phase();
    go(500);
    CHECK(cyc_off(phase(), p + 0.5f) < 0.05f, "stopped, it goes on at the tempo");
    st.glo[0] = 120;

    /* saved, then back to free */
    {
        uint32_t size;
        static uint8_t blob[8192];
        (void)h1_state(&size);
        memcpy(blob, h1_state(0), size);
        *rate = 3;
        CHECK(h1_state_load(blob, size) == 0 && st.ip[st.inst].lfo[1] == LFO_SYNC + 7, "SYNC saved with the state");
        rate = &st.ip[st.inst].lfo[1];
    }
    h1_button(H1_BTN_LFO, 1);
    go(800);
    h1_button(H1_BTN_LFO, 0);
    go(100);
    CHECK(*rate == LFO_KEY + 59, "KEY next: RATE about 2 Hz, the speed of 1/4 at 120");
    if (*rate != LFO_KEY + 59) printf("  RATE %d\n", *rate);
    h1_button(H1_BTN_LFO, 1);
    go(800);
    h1_button(H1_BTN_LFO, 0);
    go(100);
    CHECK(*rate == 59, "and FREE again at that speed");
    CHECK(h1_page() == PG_LFO, "and the page stays");

    printf("lfosync: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
