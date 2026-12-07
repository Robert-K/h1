/* The battery, on the core alone. Run by tests/run_tests.sh.
 *
 *   at boot     the first reading within five seconds: the white keys fill in from the left to the level
 *               (a quarter of them a bar, the first quarter at none), two seconds; a later first reading, nothing
 *   HOME held   HUSH and the same, for as long as it is held; USB power: a sweep, two keys lit and a dimmer tail
 *   the last bar  BATTERY LOW, again every five minutes while it lasts; once it is back, nothing */
#include <stdio.h>
#include <string.h>
#include "../core/internal.h"
#include "../core/h1.h"

static uint32_t frames, ms;
static int fails, checks;
#define CHECK(c, what) do { checks++; if (!(c)) { fails++; printf("FAIL line %d: %s\n", __LINE__, what); } } while (0)

static const uint8_t WHITE[16] = {0, 2, 4, 6, 7, 9, 11, 12, 14, 16, 18, 19, 21, 23, 24, 26};
static uint32_t whites(int n)
{
    uint32_t m = 0;
    while (n-- > 0)
        m |= 1u << WHITE[n];
    return m;
}
static uint32_t clock_now(void) { return frames; }
static int low_seen;
static void go(int msec)
{
    static int32_t out[512];
    uint32_t end = frames + (uint32_t)msec * 441u / 10u;
    while (frames < end) {
        h1_render(out, 64);
        frames += 64;
        if (frames / 750u != (frames - 64) / 750u) {
            h1_frame(ms += 17);
            if (!strcmp(h1_toast_now(), "BATTERY LOW"))
                low_seen = 1;
        }
    }
}
static int lows(int msec)
{
    int n = 0, was = 0, i;
    for (i = 0; i < msec / 100; i++) {
        go(100);
        if (!strcmp(h1_toast_now(), "BATTERY LOW") && !was)
            n++;
        was = !strcmp(h1_toast_now(), "BATTERY LOW");
    }
    return n;
}

int main(int argc, char **argv)
{
    uint32_t m;
    h1_init(44100);
    h1_clock_source(clock_now, 44100);
    if (argc > 1) {
        go(6000);
        h1_battery(3);
        go(600);
        CHECK(h1_key_leds() == 0, "a first reading after five seconds: no boot gauge");
        printf("battery late: %d/%d checks passed\n", checks - fails, checks);
        return fails != 0;
    }
    go(300);
    CHECK(h1_key_leds() == 0, "no reading yet: no gauge");
    h1_battery(2);
    go(60);
    m = h1_key_leds();
    CHECK(m && m != whites(12) && (m & ~whites(12)) == 0, "boot: filling in from the left");
    CHECK(h1_key_dim() == (whites(16) & ~m), "the rest of the white keys dim");
    go(600);
    CHECK(h1_key_leds() == whites(12), "two bars: twelve white keys");
    go(1500);
    CHECK(h1_key_leds() == 0, "gone after two seconds");
    CHECK(h1_key_dim() == (1u << H1_NKEYS) - 1u, "the keys' usual glow back");

    h1_button(H1_BTN_HOME, 1);
    go(400);
    CHECK(h1_key_leds() == 0, "HOME not yet held long enough");
    go(1200);
    CHECK(!strcmp(h1_toast_now(), "HUSH"), "HOME held: HUSH");
    CHECK(h1_key_leds() == whites(12), "HOME held: the gauge");
    go(3000);
    CHECK(h1_key_leds() == whites(12), "the gauge as long as HOME is held");
    h1_button(H1_BTN_HOME, 0);
    go(100);
    CHECK(h1_key_leds() == 0, "HOME let go: gone");

    h1_battery(4);
    h1_button(H1_BTN_HOME, 1);
    go(1300);
    {
        uint32_t all = 0, tail = 0, was = h1_key_leds();
        int few = 1, apart = 1, moved = 0, i;
        for (i = 0; i < 80; i++) {
            go(17);
            m = h1_key_leds();
            few &= __builtin_popcount(m) <= 2 && (m & ~whites(16)) == 0;
            apart &= (m & h1_key_mid()) == 0;
            all |= m;
            tail |= h1_key_mid();
            moved |= m != was;
            was = m;
        }
        CHECK(few, "USB power: two white keys lit at most");
        CHECK(all == whites(16) && moved, "USB power: the light sweeps them all, over and over");
        CHECK(tail && apart, "USB power: a dimmer tail behind it");
    }
    h1_button(H1_BTN_HOME, 0);
    go(100);

    CHECK(!low_seen, "no BATTERY LOW above the last bar");
    h1_battery(0);
    CHECK(lows(2000) == 1, "the last bar: BATTERY LOW");
    CHECK(lows(240000) == 0, "not again within five minutes");
    CHECK(lows(62000) == 1, "again after five minutes");
    h1_battery(0);
    h1_button(H1_BTN_HOME, 1);
    go(1300);
    CHECK(h1_key_leds() == whites(4), "no bars: the first quarter");
    h1_button(H1_BTN_HOME, 0);
    h1_battery(1);
    CHECK(lows(2000) == 0, "back over the last bar: quiet");
    h1_battery(0);
    CHECK(lows(2000) == 1, "down again: BATTERY LOW at once");

    printf("battery: %d/%d checks passed\n", checks - fails, checks);
    return fails != 0;
}
