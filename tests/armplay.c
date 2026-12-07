/* REC armed, then PLAY, and a first take let go of, on the core alone. Run by tests/run_tests.sh.
 *
 *   LAYERS: REC arms, PLAY starts the take there and then (with nothing yet, a new loop; over a loop, the
 *           loop plays and the take goes on top); without LAYERS PLAY disarms as before
 *   hold REC on the first take, the only layer: the take is gone and nothing runs, PLAY and REC dark
 *   BARS: FREE from the start, the bottom of the knob, 1 one up from it */
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"

static uint32_t ms;
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static void go(int msec)
{
    static int32_t out[512];
    int blocks = msec * 441 / 2560 + 1, i;
    for (i = 0; i < blocks; i++) {
        h1_render(out, 256);
        if (i % 3 == 0)
            h1_frame(ms += 17);
    }
}
static void tap(int b) { h1_button(b, 1); go(40); h1_button(b, 0); go(40); }
static void note(int key, int msec) { h1_key(key, 1); go(msec); h1_key(key, 0); go(60); }
static int state(void)
{
    SeqInfo si;
    eng_seq_info(&si);
    return si.loop_state;
}
static f32 pos(void)
{
    SeqInfo si;
    eng_seq_info(&si);
    return si.loop_pos;
}
static uint32_t lit(void) { return h1_button_leds() & (1u << H1_BTN_PLAY | 1u << H1_BTN_REC); }

int main(void)
{
    int lo, hi;
    const char *name, *text;
    f32 p;
    h1_init(44100);
    go(300);

    CHECK(st.seq[1] == BARS_FREE, "BARS is FREE from the start");
    tap(H1_BTN_SEQ);
    go(300);
    h1_control(H1_ENC_K2, &lo, &hi, &name, &text);
    CHECK(!strcmp(text, "FREE") && h1_control(H1_ENC_K2, 0, 0, 0, 0) == 0, "FREE at the bottom of the knob");
    h1_encoder(H1_ENC_K2, 1);
    go(100);
    CHECK(st.seq[1] == 0, "one up from FREE: 1 bar");
    h1_encoder(H1_ENC_K2, 20);
    go(100);
    CHECK(st.seq[1] == 7 && h1_control(H1_ENC_K2, 0, 0, 0, 0) == hi, "the top: 128");
    h1_encoder(H1_ENC_K2, -20);
    go(100);
    CHECK(st.seq[1] == BARS_FREE, "and back down to FREE");
    tap(H1_BTN_HOME);
    go(300);

    st.seq[6] = 1;
    st.seq[1] = 1;
    tap(H1_BTN_REC);
    CHECK(state() == LOOP_ARMED, "REC arms");
    tap(H1_BTN_PLAY);
    CHECK(state() == LOOP_REC, "LAYERS, nothing yet: PLAY starts the take");
    go(500);
    note(3, 200);
    go(2500);
    tap(H1_BTN_REC);
    go(300);
    CHECK(state() == LOOP_PLAY && eng_seq_has(h1_instrument()), "closed: it plays with the note");
    tap(H1_BTN_PLAY);
    go(100);
    CHECK(state() == LOOP_IDLE, "PLAY stops it");

    tap(H1_BTN_REC);
    CHECK(state() == LOOP_ARMED, "REC arms over the loop");
    tap(H1_BTN_PLAY);
    CHECK(state() == LOOP_DUB, "PLAY: the loop plays and the take records on top");
    p = pos();
    go(400);
    CHECK(pos() > p, "and it goes round");
    tap(H1_BTN_PLAY);
    go(100);
    CHECK(state() == LOOP_IDLE, "PLAY stops it again");

    st.seq[6] = 0;
    tap(H1_BTN_REC);
    tap(H1_BTN_PLAY);
    CHECK(state() == LOOP_IDLE, "without LAYERS PLAY disarms");

    /* the first take, held REC to let it go */
    st.seq[6] = 1;
    st.seq[1] = BARS_FREE;
    eng_post(EV_CLEAR, 0);
    go(100);
    CHECK(state() == LOOP_EMPTY, "all cleared");
    tap(H1_BTN_REC);
    note(5, 300);
    go(800);
    CHECK(state() == LOOP_REC, "the first take records");
    h1_button(H1_BTN_REC, 1);
    go(1000);
    h1_button(H1_BTN_REC, 0);
    go(300);
    CHECK(state() == LOOP_EMPTY, "held REC: nothing left, nothing running");
    CHECK(!eng_seq_has(h1_instrument()), "and nothing recorded");
    CHECK(!lit(), "PLAY and REC dark");
    note(5, 300);
    go(300);
    CHECK(state() == LOOP_EMPTY && !eng_seq_has(h1_instrument()), "a key after it records nothing");

    st.seq[1] = 1;
    tap(H1_BTN_REC);
    note(5, 300);
    go(500);
    h1_button(H1_BTN_REC, 1);
    go(1000);
    h1_button(H1_BTN_REC, 0);
    go(300);
    CHECK(state() == LOOP_EMPTY && !lit(), "BARS 2: the same");

    printf("armplay: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
