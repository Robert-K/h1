/* Hold REC with LAYERS on: the newest layer of the instrument in hand, on the core alone. Run by tests/run_tests.sh.
 *
 *   hold REC   the newest of its layers, even in a slot an older one had; each hold the next back, the other
 *              instruments' left; none left, it says EMPTY
 *   3 s        TAP REC: CLEAR ALL as before
 *   off        without LAYERS, the whole loop */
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
static void inst(int i) { h1_encoder(H1_ENC_PRESET, i - h1_instrument()); go(600); }
static void take(int key)
{
    tap(H1_BTN_REC);
    note(key, 200);
    go(2200);
    tap(H1_BTN_REC);
    go(300);
}
static char said[24];
static void hold_rec(int msec)
{
    h1_button(H1_BTN_REC, 1);
    go(msec);
    strcpy(said, h1_toast_now());
    h1_button(H1_BTN_REC, 0);
    go(100);
}
static uint32_t layers_of(int i)
{
    uint32_t m = 0;
    int l;
    for (l = 0; l < NLAYER; l++)
        if (st.layer[l].part && PART_INST(st.layer[l].part) == i)
            m |= 1u << l;
    return m;
}
enum { COZY, ORBIT };

int main(void)
{
    char want[24];
    h1_init(44100);
    go(300);
    st.seq[6] = 1;
    st.seq[1] = 1;

    inst(COZY);
    take(0);                                     /* slot 0 */
    take(2);                                     /* slot 1 */
    inst(ORBIT);
    take(7);                                     /* slot 2 */
    inst(COZY);
    take(4);                                     /* slot 3 */
    CHECK(layers_of(COZY) == 0xBu && layers_of(ORBIT) == 0x4u, "three COZY layers and an ORBIT one");
    eng_post(EV_CLEAR_LAY, 2);
    go(50);
    take(5);                                     /* slot 1 again, now the newest */
    CHECK(layers_of(COZY) == 0xBu, "the new take in the slot freed");

    hold_rec(1000);
    CHECK(layers_of(COZY) == 0x9u, "hold REC: the newest, in slot 1");
    CHECK(!strcmp(said, "LAYER 2 CLEARED"), "says LAYER 2 CLEARED");
    if (strcmp(said, "LAYER 2 CLEARED")) printf("  said %s\n", said);
    hold_rec(1000);
    CHECK(layers_of(COZY) == 0x1u, "again: the one before (slot 3)");
    CHECK(!strcmp(said, "LAYER 4 CLEARED"), "says LAYER 4 CLEARED");
    hold_rec(1000);
    CHECK(layers_of(COZY) == 0u, "again: the first");
    CHECK(layers_of(ORBIT) == 0x4u && eng_seq_has(ORBIT), "ORBIT's layer still there");
    hold_rec(1000);
    strcpy(want, h1_instrument_name(COZY));
    strcat(want, " EMPTY");
    CHECK(!strcmp(said, want), "none left: EMPTY");
    CHECK(layers_of(ORBIT) == 0x4u, "and ORBIT's left");

    /* held on: CLEAR ALL asked, as before */
    take(1);
    hold_rec(3300);
    CHECK(!strcmp(said, "TAP REC: CLEAR ALL"), "held three seconds: asks");
    CHECK(layers_of(COZY) == 0u && layers_of(ORBIT) == 0x4u, "the first second took COZY's one layer");
    tap(H1_BTN_REC);
    go(300);
    CHECK(!eng_seq_has(ORBIT) && !layers_of(ORBIT), "REC: all cleared");

    /* LAYERS off: the lot */
    st.seq[6] = 0;
    take(0);
    inst(ORBIT);
    take(7);
    hold_rec(1000);
    CHECK(!strcmp(said, "LOOP CLEARED") && !eng_seq_has(COZY) && !eng_seq_has(ORBIT), "LAYERS off: the whole loop");

    printf("lastlayer: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
