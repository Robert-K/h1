/* h1 - the shared effects: TONE (one knob, low-pass below the middle and high-pass above),
 * ECHO (tempo-synced ping-pong, run at half rate so 1.5 s fits in 64 KB) and SPACE (a small
 * comb/all-pass reverb). The four knobs of the FX page are all there is. */
#include "internal.h"
#include "dsp.h"

#define ECHO_N 32768u
static int16_t echo_buf[ECHO_N] H1_POOL;
static uint32_t echo_w;
static f32 echo_t = 4000.0f, echo_lp, echo_ol, echo_or;
static f32 send_s, fb_s, wet_s, room_s;

#define NCOMB 4
#define NAP 2
static const uint16_t COMB_LEN[NCOMB] = {1116, 1188, 1277, 1356};
static const uint16_t AP_LEN[NAP] = {556, 441};
#define STEREO_SPREAD 23
#define REV_TOTAL ((1116 + 1188 + 1277 + 1356) * 2 + NCOMB * STEREO_SPREAD + (556 + 441) * 2 + NAP * STEREO_SPREAD)
static int16_t rev_buf[REV_TOTAL] H1_POOL;
static int16_t *comb_b[2][NCOMB], *ap_b[2][NAP];
static uint16_t comb_n[2][NCOMB], ap_n[2][NAP], comb_i[2][NCOMB], ap_i[2][NAP];
static f32 comb_f[2][NCOMB];

static f32 tone_s[2][2], tone_k = 1.0f;
static int tone_mode;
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
            comb_n[c][i] = (uint16_t)(COMB_LEN[i] + c * STEREO_SPREAD);
            p += comb_n[c][i];
        }
        for (i = 0; i < NAP; i++) {
            ap_b[c][i] = p;
            ap_n[c][i] = (uint16_t)(AP_LEN[i] + c * STEREO_SPREAD);
            p += ap_n[c][i];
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

void fx_block(f32 *l, f32 *r, const InstParams *ip, f32 bpm)
{
    static const f32 DIV[8] = {0.125f, 0.25f, 1.0f / 3.0f, 0.5f, 0.75f, 1.0f, 1.5f, 2.0f};   /* in beats */
    f32 x, send, fb, tgt, wet, room, t;
    int n, c, i;

    /* TONE */
    t = (f32)ip->fx[3] * 0.01f;
    if (t < 0.47f) {
        tone_mode = 1;
        tone_k = onepole_k(1.0f / (H1_TAU * 180.0f * exp2fx(t / 0.47f * 6.7f)), SRf);
    } else if (t > 0.53f) {
        tone_mode = 2;
        tone_k = onepole_k(1.0f / (H1_TAU * 20.0f * exp2fx((t - 0.53f) / 0.47f * 7.2f)), SRf);
    } else
        tone_mode = 0;
    if (tone_mode) {
        f32 k = tone_k, a0 = tone_s[0][0], a1 = tone_s[0][1], b0 = tone_s[1][0], b1 = tone_s[1][1];
        for (n = 0; n < CTRL; n++) {
            f32 a = l[n], b = r[n];
            a0 += (a - a0) * k;
            a1 += (a0 - a1) * k;
            b0 += (b - b0) * k;
            b1 += (b0 - b1) * k;
            if (tone_mode == 1) {
                l[n] = a1;
                r[n] = b1;
            } else {
                l[n] = a - a1;
                r[n] = b - b1;
            }
        }
        tone_s[0][0] = a0;
        tone_s[0][1] = a1;
        tone_s[1][0] = b0;
        tone_s[1][1] = b1;
    } else
        for (c = 0; c < 2; c++)
            tone_s[c][0] = tone_s[c][1] = (c ? r[CTRL - 1] : l[CTRL - 1]);

    /* ECHO */
    x = (f32)ip->fx[0] * 0.01f;
    send = x * 0.85f;
    fb = x > 0.0f ? 0.22f + 0.56f * x : 0.0f;
    tgt = DIV[ip->fx[1] & 7] * 60.0f / bpm * SRf * 0.5f;
    while (tgt > 15800.0f)
        tgt *= 0.5f;
    if (tgt < 24.0f)
        tgt = 24.0f;
    {
        f32 ss = send_s, fs = fb_s, et = echo_t, lp = echo_lp, ol = echo_ol, orr = echo_or;
        uint32_t w = echo_w;
        for (n = 0; n < CTRL; n += 2) {
            f32 in, tl, tr;
            ss += (send - ss) * 0.02f;
            fs += (fb - fs) * 0.02f;
            et += (tgt - et) * 0.0012f;
            in = (l[n] + r[n] + l[n + 1] + r[n + 1]) * 0.25f * ss;
            tl = echo_read(w, et);
            tr = echo_read(w, et * 2.0f);
            lp += (tr * fs - lp) * 0.42f;
            echo_buf[w & (ECHO_N - 1u)] = (int16_t)(softclip(in + lp) * 32767.0f);
            w++;
            l[n] += (ol + tl) * 0.5f;
            r[n] += (orr + tr) * 0.5f;
            l[n + 1] += tl;
            r[n + 1] += tr;
            ol = tl;
            orr = tr;
        }
        send_s = ss;
        fb_s = fs;
        echo_t = et;
        echo_lp = lp;
        echo_ol = ol;
        echo_or = orr;
        echo_w = w;
    }

    /* SPACE */
    x = (f32)ip->fx[2] * 0.01f;
    wet = x * (0.25f + 0.55f * x);
    room = 0.74f + 0.235f * x;
    if (x <= 0.0f && wet_s < 0.0005f)
        return;
    {
        f32 in[CTRL], rm[CTRL], wg[CTRL], o[2][CTRL], ws = wet_s, rs = room_s;
        for (n = 0; n < CTRL; n++) {
            ws += (wet - ws) * 0.002f;
            rs += (room - rs) * 0.002f;
            wg[n] = ws;
            rm[n] = rs;
            in[n] = (l[n] + r[n]) * 0.03f + 1e-18f;
            o[0][n] = o[1][n] = 0.0f;
        }
        wet_s = ws;
        room_s = rs;
        for (c = 0; c < 2; c++) {
            for (i = 0; i < NCOMB; i++)
                comb_run(comb_b[c][i], comb_n[c][i], &comb_i[c][i], &comb_f[c][i], in, rm, o[c]);
            for (i = 0; i < NAP; i++)
                ap_run(ap_b[c][i], ap_n[c][i], &ap_i[c][i], o[c]);
        }
        for (n = 0; n < CTRL; n++) {
            l[n] += o[0][n] * wg[n] * 2.2f;
            r[n] += o[1][n] * wg[n] * 2.2f;
        }
    }
}
