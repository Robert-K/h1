/* Tap tempo, on the core alone. Run by tests/run_tests.sh.
 *
 *   EDIT + F3    taps: TEMPO from the second, the last four gaps' mean; a gap over two seconds starts again;
 *                F3 plays nothing, and EDIT's tap (the knob strip) is not done on the way up
 *   the toast    while EDIT is held, "120 BPM", F3 lit on the beat; with CLOCK IN, "CLOCK IN" and no change
 *   the beat     from the loop's start while it plays; stopped, from the tap */
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"

static uint32_t frames, ms;
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static uint32_t clock_now(void) { return frames; }
static void go(int msec)
{
    static int32_t out[512];
    uint32_t end = frames + (uint32_t)msec * 441u / 10u;
    while (frames < end) {
        h1_render(out, 64);
        frames += 64;
        if (frames / 750u != (frames - 64) / 750u)
            h1_frame(ms += 17);
    }
}
static void taps(int n, int gap)
{
    while (n--) {
        h1_key(0, 1);
        go(30);
        h1_key(0, 0);
        go(gap - 30);
    }
}
static f32 beat(void)
{
    static Vis v;
    eng_snapshot(&v);
    return v.beat;
}

int main(void)
{
    int lit = 0, dark = 0, i, hud;
    h1_init(44100);
    h1_clock_source(clock_now, 44100);
    go(300);
    st.glo[0] = 112;
    hud = st.hud;

    h1_button(H1_BTN_EDIT, 1);
    go(500);
    CHECK(!strcmp(h1_toast_now(), "112 BPM"), "EDIT held: the tempo is the toast");
    taps(1, 500);
    CHECK(st.glo[0] == 112, "one tap: no tempo yet");
    CHECK(eng_voices() == 0, "F3 with EDIT held plays nothing");
    taps(4, 500);
    CHECK(st.glo[0] == 120, "taps half a second apart: 120");
    CHECK(!strcmp(h1_toast_now(), "120 BPM"), "and the toast says so");
    for (i = 0; i < 60; i++) {
        go(17);
        if (h1_key_leds() & 1u) lit++; else dark++;
    }
    CHECK(lit > 5 && dark > 20, "F3 pulses on the beat");
    go(2500);
    taps(3, 400);
    CHECK(st.glo[0] == 150, "after a pause, a new count: 150");
    h1_button(H1_BTN_EDIT, 0);
    go(100);
    CHECK(st.hud == hud, "EDIT let go: no knob strip toggled");
    CHECK(!(h1_key_leds() & 1u) || eng_voices(), "F3 no longer the tap key");
    h1_key(0, 1);
    go(50);
    CHECK(eng_voices() > 0, "and F3 plays again");
    h1_key(0, 0);
    go(500);

    /* stopped, the beat starts at the tap */
    h1_button(H1_BTN_EDIT, 1);
    go(500);
    go(130);
    h1_key(0, 1);
    go(20);
    CHECK(beat() < 0.1f, "stopped: the beat from the tap");
    h1_key(0, 0);

    /* CLOCK IN: the tempo is the clock's */
    opt[OPT_CLOCK] = CLOCK_IN;
    go(200);
    CHECK(!strcmp(h1_toast_now(), "CLOCK IN"), "CLOCK IN: says so");
    taps(4, 300);
    CHECK(st.glo[0] == 150, "and taps change nothing");
    opt[OPT_CLOCK] = CLOCK_OFF;
    h1_button(H1_BTN_EDIT, 0);
    go(100);

    printf("tempo: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
