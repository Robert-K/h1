/* Slots, on the core alone (the slots in RAM here; tests/slots.txt has app.c's in the flash). Run by
 * tests/run_tests.sh.
 *
 *   SAVE + key   the loop, its song and the state into that slot, only stopped; the key plays nothing; no reset
 *                however long
 *   SEL + key    a slot's loop and settings back, playing on if the loop played; an empty one: everything as new;
 *                a slot from before the state went in: its loop, the settings left; SEL's tap opens KEYS
 *   SAVE+REC+key that slot emptied, only stopped
 *   a tap of SAVE  the settings saved at once, as before the slots
 *   view         held a moment, the slots on the screen and on the white keys (used lit, empty glowing, no other
 *                key); let go, every key as before at once
 *   ENV held     the resets SAVE had */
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
static void take(int key)
{
    tap(H1_BTN_REC);
    note(key, 200);
    go(2200);
    tap(H1_BTN_REC);
    go(300);
}

static uint8_t slot[H1_NSLOT][H1_LOOP_MAX + H1_SONG_MAX + sizeof(H1State)];
static uint32_t slot_n[H1_NSLOT];
static uint32_t used(void)
{
    uint32_t m = 0;
    int i;
    for (i = 0; i < H1_NSLOT; i++)
        if (slot_n[i])
            m |= 1u << i;
    return m;
}
static const void *get(int i, uint32_t *n, int load)
{
    (void)load;
    *n = slot_n[i];
    return slot_n[i] ? slot[i] : 0;
}
static int put(int i, const void *a, uint32_t n, const void *b, uint32_t sn, const void *c, uint32_t cn)
{
    memcpy(slot[i], a, n);
    memcpy(slot[i] + n, b, sn);
    memcpy(slot[i] + n + sn, c, cn);
    slot_n[i] = n + sn + cn;
    return 0;
}
static int clr(int i)
{
    slot_n[i] = 0;
    return 0;
}
static const char *with(int b, int key)          /* b held, a key tapped: what it said */
{
    static char said[24];
    h1_button(b, 1);
    go(100);
    h1_key(key, 1);
    go(30);
    strcpy(said, h1_toast_now());
    h1_key(key, 0);
    go(30);
    h1_button(b, 0);
    go(100);
    return said;
}
static int playing(void)
{
    SeqInfo si;
    eng_seq_info(&si);
    return si.loop_state == LOOP_PLAY;
}

int main(void)
{
    uint8_t k0;
    h1_init(44100);
    h1_slots(used, get, put, clr);
    go(300);
    st.seq[6] = 1;
    st.seq[1] = 1;
    take(0);
    tap(H1_BTN_PLAY);
    go(200);
    CHECK(eng_seq_has(st.inst) && !playing(), "a loop, stopped");

    CHECK(!strcmp(with(H1_BTN_SAVE, 4), "SAVED 3"), "SAVE + the third white key: SAVED 3");
    CHECK(used() == 4u, "slot 3 holds it");
    {
        uint16_t mu;
        CHECK(h1_song_layers(slot[2], slot_n[2], &mu) == 1u && mu == 0, "slot 3: one layer, heard");
    }
    h1_button(H1_BTN_SAVE, 1);
    go(100);
    CHECK(h1_key_leds() != 1u << 4, "SAVE just pressed: the keys as they were");
    go(400);
    {
        int i, lit = 0, mid = 0, dim = 0;
        for (i = 0; i < 60; i++, go(17)) {
            lit += (h1_key_leds() >> 4 & 1u) != 0;
            mid += (h1_key_mid() >> 4 & 1u) != 0;
            dim += (h1_key_dim() >> 4 & 1u) != 0;
        }
        CHECK(lit && mid && dim, "SAVE held: slot 3, the one last stored, pulses lit, mid and glowing");
    }
    h1_button(H1_BTN_SAVE, 0);
    go(100);
    with(H1_BTN_SEL, 4);
    h1_button(H1_BTN_SAVE, 1);
    go(500);
    CHECK((h1_key_dim() & ~(1u << 4)) == (1u << 0 | 1u << 2 | 1u << 6 | 1u << 7 | 1u << 9 | 1u << 11 | 1u << 12),
          "the seven empty slots' keys glow, no other key");
    h1_key(7, 1);                                /* the fifth white key: an empty slot, stored too */
    go(30);
    CHECK(eng_voices() == 0, "a key with SAVE held plays nothing");
    h1_key(7, 0);
    k0 = KNOBS_NOW(st.inst)[0] = 37;
    go(3000);
    CHECK(KNOBS_NOW(st.inst)[0] == k0 && h1_page() == 0, "SAVE held three seconds: nothing reset");
    h1_button(H1_BTN_SAVE, 0);
    go(100);
    CHECK(used() == 0x14u, "slot 5 too");
    CHECK(h1_key_leds() == 0u && h1_key_dim() == (1u << H1_NKEYS) - 1u, "SAVE let go: every key glows again at once");

    KNOBS_NOW(st.inst)[0] = 41;
    tap(H1_BTN_SAVE);
    CHECK(!strcmp(h1_toast_now(), "SAVED"), "a tap of SAVE: SAVED");
    CHECK(h1_state_asked() && h1_state_dirty(), "and the settings are asked to be saved at once");
    h1_state_saved();
    h1_button(H1_BTN_SAVE, 1);
    go(800);
    h1_button(H1_BTN_SAVE, 0);
    go(100);
    CHECK(!h1_state_asked(), "SAVE held a while and let go with no key: no save");

    /* SAVE + REC + a key: that slot emptied; neither REC's tap nor its hold does anything */
    h1_button(H1_BTN_SAVE, 1);
    go(100);
    h1_button(H1_BTN_REC, 1);
    go(100);
    h1_key(7, 1);
    go(30);
    CHECK(!strcmp(h1_toast_now(), "CLEARED 5") && used() == 0x4u, "SAVE + REC + the fifth white key: CLEARED 5");
    h1_key(7, 0);
    go(1000);
    h1_button(H1_BTN_REC, 0);
    go(30);
    h1_button(H1_BTN_SAVE, 0);
    go(200);
    CHECK(eng_seq_has(st.inst) && !playing(), "the loop left alone, not armed");
    CHECK(!strcmp(with(H1_BTN_SAVE, 7), "SAVED 5") && used() == 0x14u, "slot 5 stored again");

    /* playing: no store */
    tap(H1_BTN_PLAY);
    go(200);
    CHECK(!strcmp(with(H1_BTN_SAVE, 2), "STOP TO SAVE") && used() == 0x14u, "playing: STOP TO SAVE");
    h1_button(H1_BTN_SAVE, 1);
    h1_button(H1_BTN_REC, 1);
    go(100);
    h1_key(7, 1);
    go(30);
    CHECK(!strcmp(h1_toast_now(), "STOP TO CLEAR") && used() == 0x14u, "playing: STOP TO CLEAR");
    h1_key(7, 0);
    h1_button(H1_BTN_REC, 0);
    h1_button(H1_BTN_SAVE, 0);
    go(100);
    CHECK(playing(), "and it plays on");

    /* loads */
    h1_button(H1_BTN_REC, 1);
    go(3300);
    h1_button(H1_BTN_REC, 0);
    tap(H1_BTN_REC);
    go(300);
    CHECK(!eng_seq_has(st.inst), "all cleared");
    CHECK(!strcmp(with(H1_BTN_SEL, 4), "LOADED 3") && eng_seq_has(st.inst), "SEL + slot 3: the loop back");
    CHECK(h1_page() == 0, "SEL + key: no KEYS page");
    CHECK(!playing(), "it was stopped: stopped");
    tap(H1_BTN_PLAY);
    go(300);
    with(H1_BTN_SEL, 7);
    go(200);
    CHECK(playing() && eng_seq_has(st.inst), "loaded while playing: it plays on");
    tap(H1_BTN_PLAY);
    go(200);
    tap(H1_BTN_SEL);
    CHECK(h1_page() == PG_KEYS, "a tap of SEL: the KEYS page");
    tap(H1_BTN_SEL);

    /* the settings go with the slot: instrument, knobs, FX, ARP, tempo, MIDI's channel */
    {
        int inst = (st.inst + 3) % NINST, other = (inst + 5) % NINST;
        uint8_t knob, fx0, arp0, tempo = 97;
        h1_state_saved();
        st.inst = (uint8_t)inst;
        KNOBS_NOW(inst)[2] = 13;
        st.ip[inst].fx[0] = (uint8_t)(st.ip[inst].fx[0] == 7 ? 8 : 7);
        st.ip[inst].arp[0] = 1;
        st.glo[0] = tempo;
        opt[OPT_CHAN] = 5;
        opt_pack();
        knob = KNOBS_NOW(inst)[2];
        fx0 = st.ip[inst].fx[0];
        arp0 = st.ip[inst].arp[0];
        CHECK(!strcmp(with(H1_BTN_SAVE, 9), "SAVED 6"), "SAVE + the sixth white key");
        st.inst = (uint8_t)other;
        KNOBS(inst, st.ip[inst].algo)[2] = 88;
        st.ip[inst].fx[0] = 0;
        st.ip[inst].arp[0] = 0;
        st.glo[0] = 140;
        opt[OPT_CHAN] = 0;
        opt_pack();
        CHECK(!strcmp(with(H1_BTN_SEL, 9), "LOADED 6"), "SEL + slot 6");
        CHECK(h1_instrument() == inst && KNOBS_NOW(inst)[2] == knob && st.ip[inst].fx[0] == fx0 &&
              st.ip[inst].arp[0] == arp0, "the instrument in hand, its knobs, FX and ARP as stored");
        CHECK(st.glo[0] == tempo && h1_midi_channel() == 5, "the tempo and MIDI's channel as stored");
        CHECK(h1_state_dirty() || (go(1600), h1_state_dirty()), "and the settings are to be saved");
    }

    /* an empty slot: everything as new, the loop empty */
    CHECK(!strcmp(with(H1_BTN_SEL, 0), "INIT 1"), "SEL + an empty slot: INIT 1");
    CHECK(!eng_seq_has(st.inst) && h1_instrument() == 0 && st.glo[0] == 112 && h1_midi_channel() == 0 &&
          st.ip[0].algo == insts[0]->def.algo && KNOBS_NOW(0)[0] == insts[0]->def.knob0[0],
          "the loop gone, the first instrument, every setting as new");
    CHECK(h1_loop_dirty(), "and the empty loop is to be saved");
    CHECK(!strcmp(with(H1_BTN_SEL, 4), "LOADED 3") && eng_seq_has(st.inst), "slot 3 back after it");

    /* a slot from before the state went in: its loop and song, the settings left as they are */
    {
        uint32_t lp = 12u + 8u * ((uint32_t)slot[2][6] | (uint32_t)slot[2][7] << 8);
        slot_n[2] = lp + H1_SONG_MAX;
        st.glo[0] = 131;
        CHECK(!strcmp(with(H1_BTN_SEL, 4), "LOADED 3") && eng_seq_has(st.inst) && st.glo[0] == 131,
              "an old slot: the loop back, the tempo left");
    }

    /* the resets: on ENV */
    KNOBS_NOW(st.inst)[0] = 37;
    h1_button(H1_BTN_ENV, 1);
    go(1200);
    CHECK(KNOBS_NOW(st.inst)[0] != 37, "ENV held: the algorithm's knobs reset");
    h1_button(H1_BTN_ENV, 0);
    go(100);
    CHECK(h1_page() == 0, "and no ENV page");
    tap(H1_BTN_ENV);
    CHECK(h1_page() == PG_ENV, "a tap of ENV: its page");

    printf("slots: %d checks, %d failed\n", checks, fails);
    return fails != 0;
}
