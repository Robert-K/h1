/* SEQ's BARS FREE, on the core alone. Run by tests/run_tests.sh.
 *
 *   REC arms, the first key starts the take, REC again ends it at the nearest bar line: short of it the take
 *   records on up to it, past it what was played after the line is the loop's start. PLAY ends it the same way,
 *   stopped. Under half a bar is a bar. Over a loop, from the bar of its first note to REC, the nearest that
 *   fits: a part of the loop, repeated out over it, or a multiple, the loop repeated under it. Untouched, a take
 *   ends at 128 bars. FREE is saved with the state. */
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
static void tap(int b) { h1_button(b, 1); go(20); h1_button(b, 0); go(20); }
static void note(int key, int msec) { h1_key(key, 1); go(msec); h1_key(key, 0); }

static uint32_t loop_ticks(void)
{
    uint32_t n;
    const uint8_t *p = (const uint8_t *)h1_loop(&n);
    return (uint32_t)p[8] | (uint32_t)p[9] << 8;
}
/* the tick of the note-on of MIDI note nt (-1: none), and how many note-ons there are */
static int on_at(int nt, int *count)
{
    uint32_t n, i, ne;
    int at = -1, c = 0;
    const uint8_t *p = (const uint8_t *)h1_loop(&n);
    ne = (uint32_t)p[6] | (uint32_t)p[7] << 8;
    for (i = 0; i < ne; i++) {
        const uint8_t *e = p + 12 + i * 8;
        if (e[3] & 1) {
            c++;
            if (e[2] == nt)
                at = (int)((uint32_t)e[0] | (uint32_t)e[1] << 8);
        }
    }
    if (count) *count = c;
    return at;
}
static int count_of(int nt)
{
    int c = 0;
    uint32_t n, i, ne;
    const uint8_t *p = (const uint8_t *)h1_loop(&n);
    ne = (uint32_t)p[6] | (uint32_t)p[7] << 8;
    for (i = 0; i < ne; i++)
        if ((p[12 + i * 8 + 3] & 1) && p[12 + i * 8 + 2] == nt)
            c++;
    return c;
}
static int ordered(void)
{
    uint32_t n, i, ne;
    const uint8_t *p = (const uint8_t *)h1_loop(&n);
    ne = (uint32_t)p[6] | (uint32_t)p[7] << 8;
    for (i = 1; i < ne; i++)
        if ((p[12 + i * 8] | p[13 + i * 8] << 8) < (p[4 + i * 8] | p[5 + i * 8] << 8))
            return 0;
    return 1;
}
static int playing(void)
{
    SeqInfo si;
    eng_seq_info(&si);
    return si.loop_state == LOOP_PLAY;
}
static void clear(void)
{
    h1_button(H1_BTN_REC, 1);
    go(3500);
    h1_button(H1_BTN_REC, 0);
    go(50);
    tap(H1_BTN_REC);
    go(300);
}

/* the panel's key k sounds MIDI note 53 + k (F3, octave 0, no scale) */
#define NT(k) (53 + (k))
#define BAR 2000                                 /* ms: a bar of 4/4 at 120 */

int main(void)
{
    int at, n;
    SeqInfo si;
    h1_init(44100);
    go(300);
    st.seq[6] = 1;                               /* LAYERS */
    st.seq[3] = 0;                               /* SNAP FREE: the notes where they were played */
    st.seq[2] = 0;                               /* 4/4 */
    st.seq[5] = CLICK_OFF;
    st.glo[0] = 120;
    st.octave = 0;
    st.keys[1] = 0;
    st.seq[1] = BARS_FREE;

    /* ---- REC a little past the third bar line: 3 bars, the late note at the loop's start ---- */
    tap(H1_BTN_REC);
    go(500);
    eng_seq_info(&si);
    CHECK(si.loop_state == LOOP_ARMED && !si.free_bars, "armed: waiting for a key");
    note(0, 100);                                /* the take starts here */
    go(BAR - 100 - 20);
    note(2, 100);                                /* bar 2 */
    go(BAR * 2 - 100 - 60);
    eng_seq_info(&si);
    CHECK(si.free_bars == 3, "the screen counts the bars of a FREE take");
    go(100);
    note(4, 100);                                /* just past bar 3's end: the next pass's start */
    go(100);
    tap(H1_BTN_REC);
    CHECK(loop_ticks() == 3u * 384u, "REC past the third bar line: a 3-bar loop");
    CHECK(playing() && !eng_loop_taking(), "and it plays on, the take ended");
    at = on_at(NT(4), &n);
    CHECK(at >= 0 && at < 40 && n == 3, "the note after the line is at the loop's start");
    if (!(at >= 0 && at < 40)) printf("  at %d, %d notes\n", at, n);
    CHECK(ordered(), "the loop's notes in order of tick");
    at = on_at(NT(2), 0);
    CHECK(at > 370 && at < 400, "the bar-2 note where it was");
    tap(H1_BTN_PLAY);
    go(200);
    clear();

    /* ---- REC short of the bar line: the take records on up to it ---- */
    tap(H1_BTN_REC);
    note(0, 100);
    go(BAR * 2 - 100 - 300);                     /* 1.85 bars */
    tap(H1_BTN_REC);
    CHECK(eng_loop_taking() && loop_ticks() == 2u * 384u, "REC at 1.85 bars: 2 bars, still recording");
    note(5, 50);                                 /* before the line: in the take */
    go(400);
    CHECK(!eng_loop_taking() && playing(), "at the line the take ends and the loop plays");
    at = on_at(NT(5), &n);
    CHECK(at > 700 && at < 768 && n == 2, "a note played after REC, before the line, recorded");
    tap(H1_BTN_PLAY);
    go(200);
    clear();

    /* ---- under half a bar: a bar ---- */
    tap(H1_BTN_REC);
    note(0, 100);
    go(400);
    tap(H1_BTN_REC);
    go(BAR);
    CHECK(loop_ticks() == 384u && playing(), "REC at a quarter bar: a 1-bar loop");
    tap(H1_BTN_PLAY);
    go(200);
    clear();

    /* ---- PLAY ends it too, stopped ---- */
    tap(H1_BTN_REC);
    note(0, 100);
    go(BAR * 4 - 100 - 200);                     /* 3.9 bars */
    tap(H1_BTN_PLAY);
    go(100);
    CHECK(loop_ticks() == 4u * 384u && eng_loop_quiet(), "PLAY at 3.9 bars: a 4-bar loop, stopped");

    /* ---- over the loop, 1.6 bars from the bar of its first note: 2 bars, on up to them, twice over 4 ---- */
    tap(H1_BTN_PLAY);
    go(BAR / 2);
    tap(H1_BTN_REC);
    note(7, 100);                                /* 0.55 bars: the take is from bar 0 */
    go(BAR);
    tap(H1_BTN_REC);                             /* 1.6 */
    go(50);
    CHECK(eng_loop_taking(), "short of 2 bars: recording on");
    go(BAR / 2);
    CHECK(!eng_loop_taking() && playing() && loop_ticks() == 4u * 384u, "then a 4-bar loop, playing");
    CHECK(count_of(NT(7)) == 2 && ordered(), "the 2-bar take twice over it");

    /* ---- past the loop's end: the loop repeated out under the take, ended at the nearest end ---- */
    tap(H1_BTN_PLAY);
    tap(H1_BTN_PLAY);                            /* (the loop from its start: 40 ms in) */
    go(460);
    tap(H1_BTN_REC);                             /* 0.25 bars */
    note(1, 100);                                /* the take is from bar 0 */
    go(11000 - 640);
    note(9, 100);                                /* 5.5 bars: over the loop's repeat */
    go(16200 - 11100);
    eng_seq_info(&si);
    CHECK(si.free_bars == 9, "the screen counts the bars of a FREE overdub");
    tap(H1_BTN_REC);                             /* 8.1 bars */
    go(50);
    CHECK(loop_ticks() == 8u * 384u && playing() && !eng_loop_taking(), "REC at 8.1 bars over 4: an 8-bar loop");
    at = on_at(NT(9), 0);
    CHECK(at > 2100 - 20 && at < 2112 + 20, "the take's note where it was played");
    if (!(at > 2080 && at < 2132)) printf("  at %d\n", at);
    CHECK(count_of(NT(0)) == 2 && count_of(NT(7)) == 4 && count_of(NT(1)) == 1, "the layers under it twice: the loop repeated out");
    CHECK(ordered(), "the loop's notes in order of tick");

    /* ---- 2 bars over 8, REC just past them: four times over the 8 ---- */
    tap(H1_BTN_PLAY);
    tap(H1_BTN_PLAY);
    go(3000 - 40);
    tap(H1_BTN_REC);                             /* 1.5 bars */
    go(4100 - 3040);
    note(12, 100);                               /* 2.05: the take is from bar 2 */
    go(6000 - 4200);
    note(14, 100);                               /* 3.0 */
    go(8100 - 6100);
    note(16, 50);                                /* 4.05: after its 2 bars, so the start of the next */
    go(150);
    tap(H1_BTN_REC);                             /* 4.1 */
    go(50);
    CHECK(!eng_loop_taking() && playing() && loop_ticks() == 8u * 384u, "2 bars over 8: the loop stays 8");
    CHECK(count_of(NT(12)) == 4 && count_of(NT(14)) == 4, "the 2 bars four times over it");
    at = on_at(NT(16), &n);
    CHECK(count_of(NT(16)) == 4 && at % 768 < 60, "the note after them at their start, four times");
    if (!(at % 768 < 60)) printf("  at %d\n", at);
    CHECK(ordered(), "the loop's notes in order of tick");

    /* ---- short of an end: recorded on up to it ---- */
    tap(H1_BTN_PLAY);
    tap(H1_BTN_PLAY);
    go(460);
    tap(H1_BTN_REC);
    note(3, 100);
    go(31000 - 640);                             /* 15.5 bars over 8 */
    tap(H1_BTN_REC);
    CHECK(eng_loop_taking() && loop_ticks() == 16u * 384u, "REC at 15.5 bars over 8: 16, still recording");
    note(11, 100);
    go(1500);
    CHECK(!eng_loop_taking() && playing() && loop_ticks() == 16u * 384u, "at its end the take ends and it plays");
    CHECK(count_of(NT(11)) == 1 && count_of(NT(9)) == 2 && count_of(NT(12)) == 8 && ordered(),
          "the note after REC in it; the 8 bars twice");
    tap(H1_BTN_PLAY);
    go(200);
    clear();

    /* ---- untouched: 128 bars, then it plays ---- */
    st.glo[0] = 240;
    tap(H1_BTN_REC);
    note(0, 100);
    go(128 * 1000 + 500);
    CHECK(loop_ticks() == 128u * 384u && playing() && !eng_loop_taking(), "untouched, a FREE take ends at 128 bars");
    tap(H1_BTN_PLAY);
    go(200);
    clear();
    st.glo[0] = 120;

    /* ---- SNAP 1/8: a note just short of the line goes onto it, so to the loop's start, and the loop keeps it ---- */
    tap(H1_BTN_PLAY);
    go(200);
    clear();
    st.seq[3] = 2;
    tap(H1_BTN_REC);
    note(0, 100);
    go(BAR * 2 - 100 - 110);                     /* 1.945 bars: 747 ticks, to the eighth at 768 */
    note(6, 40);
    tap(H1_BTN_REC);                             /* 1.975 bars (REC on its way up), short of the line */
    go(BAR / 4);
    CHECK(loop_ticks() == 2u * 384u, "a 2-bar loop");
    at = on_at(NT(6), &n);
    CHECK(at == 0 && n == 2, "the note snapped onto the line: at the loop's start, not past its end");
    if (at != 0) printf("  at %d of %u\n", at, loop_ticks());
    {
        uint32_t size;
        static uint8_t blob[H1_LOOP_MAX];
        const void *s = h1_loop(&size);
        memcpy(blob, s, size);
        CHECK(h1_loop_load(blob, size) == 0 && on_at(NT(6), &n) == 0 && n == 2, "and kept by a save and a load");
    }
    st.seq[3] = 0;
    tap(H1_BTN_PLAY);
    go(200);

    /* ---- saved ---- */
    {
        uint32_t size;
        static uint8_t blob[8192];
        const void *s = h1_state(&size);
        memcpy(blob, s, size);
        st.seq[1] = 1;
        CHECK(h1_state_load(blob, size) == 0 && st.seq[1] == BARS_FREE, "FREE saved with the state");
    }

    printf("free: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
