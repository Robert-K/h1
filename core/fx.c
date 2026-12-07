/* h1 - the shared effects: TONE (one knob, low-pass below the middle and high-pass above),
 * ECHO (tempo-synced ping-pong, run at half rate so 1.5 s fits in 64 KB) and SPACE (a small
 * comb/all-pass reverb). One echo and one reverb for everything: each instrument sends to them at its own
 * ECHO and SPACE, their repeats and their room are those of the largest send that is playing, and TIME is
 * everyone's. TONE is an instrument's own, over its sound (fx_tone). */
#include "internal.h"
#include "dsp.h"

#define ECHO_N 32768u
static int16_t echo_buf[ECHO_N] H1_POOL;
static uint32_t echo_w;
static f32 echo_t = 4000.0f, echo_lp, echo_ol, echo_or;
static f32 fb_s, wet_s, room_s;

#define NCOMB 4
#define NAP 2
static const uint16_t COMB_LEN[NCOMB] = {1116, 1188, 1277, 1356};
static const uint16_t AP_LEN[NAP] = {556, 441};
#define STEREO_SPREAD 23
#define REV_TOTAL ((1116 + 1188 + 1277 + 1356) * 2 + NCOMB * STEREO_SPREAD + (556 + 441) * 2 + NAP * STEREO_SPREAD)
static int16_t rev_buf[REV_TOTAL] H1_POOL;
static int16_t *comb_b[2][NCOMB], *ap_b[2][NAP];
static uint16_t comb_i[2][NCOMB], ap_i[2][NAP];
#define COMB_N(c, i) (COMB_LEN[i] + (c) * STEREO_SPREAD)
#define AP_N(c, i) (AP_LEN[i] + (c) * STEREO_SPREAD)
static f32 comb_f[2][NCOMB];

static uint32_t rev_idle;
#define REV_TAIL (12u * 44100u / CTRL)          /* control blocks: the tail at full SPACE is 90 dB down by then */
static f32 SRf = 44100.0f;

/* The reverb's lines hold the top half of a float (eight bits of mantissa): its tail keeps its precision all
 * the way down, as fixed point would not, and its noise, about 65 dB under the sound at full SPACE, is lost in a
 * tail that is noise itself. */
static inline int16_t rev_put(f32 x)
{
    union { f32 f; uint32_t u; } c;
    c.f = x;
    return (int16_t)((c.u + 0x8000u) >> 16);
}

static inline f32 rev_get(int16_t h)
{
    union { f32 f; uint32_t u; } c;
    c.u = (uint32_t)(uint16_t)h << 16;
    return c.f;
}

void fx_init(f32 sr)
{
    int16_t *p = rev_buf;
    int c, i;
    SRf = sr;
    for (c = 0; c < 2; c++) {
        for (i = 0; i < NCOMB; i++) {
            comb_b[c][i] = p;
            p += COMB_N(c, i);
        }
        for (i = 0; i < NAP; i++) {
            ap_b[c][i] = p;
            p += AP_N(c, i);
        }
    }
}

/* The read position is worked out in whole samples first and only the fraction is a float:
 * echo_w counts up for as long as the unit is on, and (f32)echo_w - delay lost the fraction
 * after about 13 minutes, then whole samples, so the echo went grainy until a restart. */
static inline f32 echo_read(uint32_t w, f32 delay)
{
    int32_t d = ifloor(delay);
    f32 fr = 1.0f - (delay - (f32)d), a, b;
    uint32_t i = w - (uint32_t)d - 1u;           /* pos = w - delay = i + fr */
    a = (f32)echo_buf[i & (ECHO_N - 1u)];
    b = (f32)echo_buf[(i + 1u) & (ECHO_N - 1u)];
    return (a + (b - a) * fr) * (1.0f / 32768.0f);
}

/* One comb over the block, its output added to acc. */
static inline void comb_run(int16_t *buf, uint32_t len, uint16_t *ki, f32 *fi, const f32 *in, const f32 *rm, f32 *acc)
{
    uint32_t k = *ki;
    f32 f = *fi;
    int n = 0;
    while (n < CTRL) {
        int e = n + (int)imin(CTRL - n, (int32_t)(len - k));
        int16_t *p = buf + k;
        k += (uint32_t)(e - n);
        for (; n < e; n++, p++) {
            f32 y = rev_get(*p);
            f = y * 0.68f + f * 0.32f;
            *p = rev_put(in[n] + f * rm[n]);
            acc[n] += y;
        }
        if (k >= len)
            k = 0;
    }
    *ki = (uint16_t)k;
    *fi = f;
}

/* One all-pass over the block, in place. */
static inline void ap_run(int16_t *buf, uint32_t len, uint16_t *ki, f32 *acc)
{
    uint32_t k = *ki;
    int n = 0;
    while (n < CTRL) {
        int e = n + (int)imin(CTRL - n, (int32_t)(len - k));
        int16_t *p = buf + k;
        k += (uint32_t)(e - n);
        for (; n < e; n++, p++) {
            f32 y = rev_get(*p), x = acc[n];
            *p = rev_put(x + y * 0.5f);
            acc[n] = y - x;
        }
        if (k >= len)
            k = 0;
    }
    *ki = (uint16_t)k;
}

/* The reverb's two sides share nothing: the right one goes to the second core while this one makes the left. */
static struct { const f32 *in, *rm; f32 *o[2]; } rj;

static void rev_side(uint32_t c)
{
    int i;
    for (i = 0; i < NCOMB; i++)
        comb_run(comb_b[c][i], COMB_N(c, i), &comb_i[c][i], &comb_f[c][i], rj.in, rj.rm, rj.o[c]);
    for (i = 0; i < NAP; i++)
        ap_run(ap_b[c][i], AP_N(c, i), &ap_i[c][i], rj.o[c]);
}

void fx_block(f32 *l, f32 *r, const f32 *es, const f32 *ss, int time, f32 echo, f32 space, f32 bpm,
              int (*c2_run)(void (*fn)(uint32_t), uint32_t arg), int (*c2_wait)(void))
{
    static const f32 DIV[8] = {0.125f, 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};   /* in beats */
    f32 fb, tgt, wet, room, er[CTRL];
    int n, on2;

    /* ECHO */
    fb = echo > 0.0f ? 0.22f + 0.56f * echo : 0.0f;
    tgt = DIV[time & 7] * 60.0f / bpm * SRf * 0.5f;
    while (tgt > 15800.0f)
        tgt *= 0.5f;
    if (tgt < 24.0f)
        tgt = 24.0f;
    {
        f32 fs = fb_s, et = echo_t, lp = echo_lp, ol = echo_ol, orr = echo_or;
        uint32_t w = echo_w;
        for (n = 0; n < CTRL; n += 2) {
            f32 in, tl, tr;
            fs += (fb - fs) * 0.02f;
            et += (tgt - et) * 0.0012f;
            in = (es[n] + es[n + 1]) * 0.25f;
            tl = echo_read(w, et);
            tr = echo_read(w, et * 2.0f);
            lp += (tr * fs - lp) * 0.42f;
            echo_buf[w & (ECHO_N - 1u)] = (int16_t)(softclip(in + lp) * 32767.0f);
            w++;
            er[n] = (ol + tl) * 0.5f + (orr + tr) * 0.5f;
            er[n + 1] = tl + tr;
            l[n] += (ol + tl) * 0.5f;
            r[n] += (orr + tr) * 0.5f;
            l[n + 1] += tl;
            r[n + 1] += tr;
            ol = tl;
            orr = tr;
        }
        fb_s = fs;
        echo_t = et;
        echo_lp = lp;
        echo_ol = ol;
        echo_or = orr;
        echo_w = w;
    }

    /* SPACE */
    wet = space * (0.25f + 0.55f * space);
    room = 0.74f + 0.235f * space;
    {
        f32 in[CTRL], rm[CTRL], o[2][CTRL], ws = wet_s, rs = room_s, fed = 0.0f;
        for (n = 0; n < CTRL; n++) {
            ws += (wet - ws) * 0.002f;
            rs += (room - rs) * 0.002f;
            rm[n] = rs;
            in[n] = (ss[n] + er[n] * ws) * 0.03f;
            fed = maxf(fed, absf(in[n]));
            in[n] += 1e-18f;
            o[0][n] = o[1][n] = 0.0f;
        }
        wet_s = ws;
        room_s = rs;
        rev_idle = fed > 1e-9f ? 0u : rev_idle + 1u;
        if (rev_idle > REV_TAIL)
            return;
        rj.in = in;
        rj.rm = rm;
        rj.o[0] = o[0];
        rj.o[1] = o[1];
        on2 = c2_run && c2_run(rev_side, 1);
        rev_side(0);
        if (!on2 || c2_wait() != 0)
            rev_side(1);
        for (n = 0; n < CTRL; n++) {
            l[n] += o[0][n] * 2.2f;
            r[n] += o[1][n] * 2.2f;
        }
    }
}

void fx_tone(f32 z[2][2], int t, f32 *l, f32 *r)
{
    f32 x = (f32)t * 0.01f, k;
    int n, hp;
    if (x >= 0.47f && x <= 0.53f) {
        z[0][0] = z[0][1] = l[CTRL - 1];
        z[1][0] = z[1][1] = r[CTRL - 1];
        return;
    }
    hp = x > 0.53f;
    k = hp ? onepole_k(1.0f / (H1_TAU * 20.0f * exp2fx((x - 0.53f) / 0.47f * 7.2f)), SRf)
           : onepole_k(1.0f / (H1_TAU * 180.0f * exp2fx(x / 0.47f * 6.7f)), SRf);
    {
        f32 a0 = z[0][0], a1 = z[0][1], b0 = z[1][0], b1 = z[1][1];
        for (n = 0; n < CTRL; n++) {
            f32 a = l[n], b = r[n];
            a0 += (a - a0) * k;
            a1 += (a0 - a1) * k;
            b0 += (b - b0) * k;
            b1 += (b0 - b1) * k;
            l[n] = hp ? a - a1 : a1;
            r[n] = hp ? b - b1 : b1;
        }
        z[0][0] = a0;
        z[0][1] = a1;
        z[1][0] = b0;
        z[1][1] = b1;
    }
}
