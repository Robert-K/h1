/* LFO KEY, on the core alone. Run by tests/run_tests.sh.
 *
 *   hold LFO     FREE, SYNC, KEY and round to FREE, RATE about the same speed all the way
 *   a note       starts the LFO from the top; one played while another is held (legato) leaves it going
 *   saved        with the state, and in a layer */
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
static void hold_lfo(void)
{
    h1_button(H1_BTN_LFO, 1);
    go(800);
    h1_button(H1_BTN_LFO, 0);
    go(100);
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
    *rate = 50;

    hold_lfo();
    CHECK(*rate == LFO_SYNC + 4, "first hold: SYNC");
    hold_lfo();
    CHECK(*rate == LFO_KEY + 48, "second hold: KEY, RATE 1 Hz, as 1/2 at 120");
    if (*rate != LFO_KEY + 48) printf("  RATE %d\n", *rate);
    CHECK(!strcmp(h1_toast_now(), "LFO KEY"), "says LFO KEY");
    h1_control(H1_ENC_K2, 0, 0, 0, &text);
    CHECK(!strcmp(text, "48"), "RATE says 48");
    h1_encoder(H1_ENC_K2, 1);
    go(100);
    CHECK(*rate == LFO_KEY + 49, "turned: 49, still KEY");
    h1_encoder(H1_ENC_K2, -1);
    go(100);

    /* a note starts it from the top */
    go(400);
    h1_key(5, 1);
    go(20);
    p = phase();
    CHECK(p < 0.05f, "a note: from the top");
    if (p >= 0.05f) printf("  at %.3f\n", p);
    go(300);
    p = phase();
    CHECK(p > 0.28f && p < 0.38f, "a third of a second at 1 Hz: a third of the cycle");
    if (p <= 0.28f || p >= 0.38f) printf("  at %.3f\n", p);
    h1_key(7, 1);                                /* legato: the first still held */
    go(20);
    CHECK(phase() > p, "a second note over the first: it goes on");
    h1_key(5, 0);
    h1_key(7, 0);
    go(200);
    CHECK(phase() > 0.5f, "let go: it goes on");
    h1_key(9, 1);
    go(20);
    CHECK(phase() < 0.05f, "a new note with none held: from the top again");
    h1_key(9, 0);
    go(400);

    /* FREE runs on through a note */
    hold_lfo();
    CHECK(*rate == 48, "third hold: FREE, at the same RATE");
    p = phase();
    h1_key(5, 1);
    go(20);
    CHECK(phase() > p, "FREE: a note leaves it going");
    h1_key(5, 0);

    /* saved, with the state and in a layer */
    {
        uint32_t size;
        static uint8_t blob[8192];
        *rate = LFO_KEY + 77;
        st.layer[0].part = (uint8_t)(1 + st.inst * NALGO);
        st.layer[0].lfo[1] = LFO_KEY + 33;
        (void)h1_state(&size);
        memcpy(blob, h1_state(0), size);
        *rate = 3;
        CHECK(h1_state_load(blob, size) == 0 && st.ip[st.inst].lfo[1] == LFO_KEY + 77, "KEY saved with the state");
        CHECK(st.layer[0].lfo[1] == LFO_KEY + 33, "and a layer's KEY kept");
    }

    printf("lfokey: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
