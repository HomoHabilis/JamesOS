/* SMK-37 chord logic: pads, lock, key mode, notes, names. */
#undef NDEBUG
#include "smk37_chord.h"
#include "smk37_chord.h"   /* include guard */
#include <assert.h>
#include <string.h>

static smk_chord_t s;
static void tap(uint32_t f) { smk_chord_func(&s, f, 1u); smk_chord_func(&s, f, 0u); }
static void is(uint32_t type, uint32_t ext)
{
    uint32_t t, e; smk_chord_effective(&s, &t, &e);
    assert(t == type && e == ext);
}
static void notes(uint32_t root, uint32_t type, uint32_t ext, int32_t v, uint32_t max, const uint8_t *want, uint32_t n)
{
    uint8_t out[8]; uint32_t c = smk_chord_notes(root, type, ext, v, max, out);
    assert(c == n && !memcmp(out, want, n));
}
static void name(uint32_t r, uint32_t t, uint32_t e, const char *n, const char *x)
{
    char a[8], b[16]; smk_chord_name(r, t, e, a, b);
    assert(!strcmp(a, n) && !strcmp(b, x));
}
static void key(uint32_t tonic, uint32_t scale, uint32_t root, uint32_t want_root, uint32_t want_type)
{
    smk_chord_t z; memset(&z, 0, sizeof z);
    smk_chord_key_t k = {1u, (uint8_t)tonic, (uint8_t)scale};
    uint32_t r, t, e; smk_chord_resolve(&z, &k, root, &r, &t, &e);
    assert(r == want_root && t == want_type && e == 0u);
}

int main(void)
{
    /* Lock off. */
    memset(&s, 0, sizeof s); is(SMK_CHORD_NONE, 0u);
    smk_chord_func(&s, SMK_CH_MIN, 1u); smk_chord_func(&s, SMK_CH_MAJ, 1u); is(SMK_CHORD_MAJ, 0u);
    smk_chord_func(&s, SMK_CH_MAJ, 0u); is(SMK_CHORD_MIN, 0u);
    smk_chord_func(&s, SMK_CH_E7, 1u); smk_chord_func(&s, SMK_CH_E9, 1u); is(SMK_CHORD_MIN, SMK_EXT_7 | SMK_EXT_9);
    smk_chord_func(&s, SMK_CH_MIN, 0u); is(SMK_CHORD_NONE, SMK_EXT_7 | SMK_EXT_9);
    smk_chord_func(&s, SMK_CH_E7, 0u); smk_chord_func(&s, SMK_CH_E9, 0u); is(SMK_CHORD_NONE, 0u);
    assert(smk_chord_func(&s, SMK_CH_LOCK, 1u) == 3u && smk_chord_func(&s, SMK_CH_LOCK, 0u) == 0u);
    assert(smk_chord_func(&s, SMK_CH_LOCK, 1u) == 3u); smk_chord_func(&s, SMK_CH_LOCK, 0u);

    /* Lock on latches what is held; off clears. */
    smk_chord_panic(&s);
    smk_chord_func(&s, SMK_CH_SUS, 1u); smk_chord_func(&s, SMK_CH_E6, 1u);
    smk_chord_func(&s, SMK_CH_LOCK, 1u); smk_chord_func(&s, SMK_CH_LOCK, 0u); is(SMK_CHORD_SUS, SMK_EXT_6);
    smk_chord_func(&s, SMK_CH_SUS, 0u); smk_chord_func(&s, SMK_CH_E6, 0u); is(SMK_CHORD_SUS, SMK_EXT_6);
    tap(SMK_CH_LOCK); is(SMK_CHORD_NONE, 0u);

    /* The manual's example. */
    smk_chord_panic(&s); tap(SMK_CH_LOCK);
    smk_chord_func(&s, SMK_CH_MIN, 1u); is(SMK_CHORD_MIN, 0u); smk_chord_func(&s, SMK_CH_MIN, 0u); is(SMK_CHORD_MIN, 0u);
    tap(SMK_CH_E6); is(SMK_CHORD_MIN, SMK_EXT_6);
    tap(SMK_CH_E9); is(SMK_CHORD_MIN, SMK_EXT_6 | SMK_EXT_9);
    tap(SMK_CH_E9); is(SMK_CHORD_MIN, SMK_EXT_6);
    tap(SMK_CH_MAJ); is(SMK_CHORD_MAJ, 0u);

    /* Same type again turns it off on release; extensions come back. */
    tap(SMK_CH_EM7); is(SMK_CHORD_MAJ, SMK_EXT_M7);
    smk_chord_func(&s, SMK_CH_MAJ, 1u); is(SMK_CHORD_MAJ, SMK_EXT_M7);
    smk_chord_func(&s, SMK_CH_MAJ, 0u); is(SMK_CHORD_NONE, SMK_EXT_M7);
    tap(SMK_CH_MAJ); is(SMK_CHORD_MAJ, SMK_EXT_M7);

    /* Pads together in one gesture. */
    smk_chord_func(&s, SMK_CH_MIN, 1u); smk_chord_func(&s, SMK_CH_E6, 1u);
    smk_chord_func(&s, SMK_CH_MIN, 0u); smk_chord_func(&s, SMK_CH_E6, 0u); is(SMK_CHORD_MIN, SMK_EXT_6);
    smk_chord_func(&s, SMK_CH_MIN, 1u); smk_chord_func(&s, SMK_CH_E9, 1u);   /* off cancelled by the extension */
    smk_chord_func(&s, SMK_CH_MIN, 0u); smk_chord_func(&s, SMK_CH_E9, 0u); is(SMK_CHORD_MIN, SMK_EXT_6 | SMK_EXT_9);

    /* Key mode. */
    key(0u, 0u, 60u, 60u, SMK_CHORD_MAJ); key(0u, 0u, 62u, 62u, SMK_CHORD_MIN); key(0u, 0u, 64u, 64u, SMK_CHORD_MIN);
    key(0u, 0u, 65u, 65u, SMK_CHORD_MAJ); key(0u, 0u, 67u, 67u, SMK_CHORD_MAJ); key(0u, 0u, 69u, 69u, SMK_CHORD_MIN);
    key(0u, 0u, 71u, 71u, SMK_CHORD_DIM); key(0u, 0u, 61u, 60u, SMK_CHORD_SUS);
    key(9u, 1u, 69u, 69u, SMK_CHORD_MIN); key(9u, 1u, 71u, 71u, SMK_CHORD_DIM);
    key(9u, 1u, 72u, 72u, SMK_CHORD_MAJ); key(9u, 1u, 76u, 76u, SMK_CHORD_MIN);
    key(4u, 0u, 64u, 64u, SMK_CHORD_MAJ); key(4u, 0u, 68u, 68u, SMK_CHORD_MIN); key(4u, 0u, 75u, 75u, SMK_CHORD_DIM);
    key(4u, 0u, 60u, 59u, SMK_CHORD_SUS);
    {   /* a held type overrides; extensions apply; key off gives a single note */
        smk_chord_t z; memset(&z, 0, sizeof z); smk_chord_key_t k = {1u, 0u, 0u}; uint32_t r, t, e;
        smk_chord_func(&z, SMK_CH_E7, 1u); smk_chord_resolve(&z, &k, 61u, &r, &t, &e);
        assert(r == 60u && t == SMK_CHORD_SUS && e == SMK_EXT_7);
        smk_chord_func(&z, SMK_CH_DIM, 1u); smk_chord_resolve(&z, &k, 62u, &r, &t, &e);
        assert(r == 62u && t == SMK_CHORD_DIM && e == SMK_EXT_7);
        smk_chord_panic(&z); k.enabled = 0u; smk_chord_resolve(&z, &k, 62u, &r, &t, &e);
        assert(r == 62u && t == SMK_CHORD_NONE && e == 0u);
    }

    /* Notes. */
    notes(60u, SMK_CHORD_NONE, SMK_EXT_9, 0, 8u, (const uint8_t[]){60}, 1u);
    notes(60u, SMK_CHORD_DIM, 0u, 0, 8u, (const uint8_t[]){60, 63, 66}, 3u);
    notes(60u, SMK_CHORD_MIN, 0u, 0, 8u, (const uint8_t[]){60, 63, 67}, 3u);
    notes(60u, SMK_CHORD_MAJ, 0u, 0, 8u, (const uint8_t[]){60, 64, 67}, 3u);
    notes(60u, SMK_CHORD_SUS, 0u, 0, 8u, (const uint8_t[]){60, 65, 67}, 3u);
    notes(60u, SMK_CHORD_MAJ, 15u, 0, 8u, (const uint8_t[]){60, 64, 67, 69, 70, 71, 74}, 7u);
    notes(60u, SMK_CHORD_MAJ, 15u, 0, 6u, (const uint8_t[]){60, 64, 69, 70, 71, 74}, 6u);
    notes(60u, SMK_CHORD_MAJ, 15u, 0, 3u, (const uint8_t[]){60, 64, 69}, 3u);
    notes(60u, SMK_CHORD_MAJ, 0u, 1, 8u, (const uint8_t[]){64, 67, 72}, 3u);
    notes(60u, SMK_CHORD_MAJ, 0u, 2, 8u, (const uint8_t[]){67, 72, 76}, 3u);
    notes(60u, SMK_CHORD_MAJ, 0u, -1, 8u, (const uint8_t[]){55, 60, 64}, 3u);
    for (int32_t r = 0; r < 128; ++r) for (int32_t v = -12; v <= 12; ++v) for (uint32_t m = 1u; m <= 8u; ++m) {
        uint8_t out[8]; uint32_t c = smk_chord_notes((uint32_t)r, SMK_CHORD_MAJ, 15u, v, m, out);
        assert(c >= 1u && c <= m);
        for (uint32_t i = 0u; i < c; ++i) { assert(out[i] <= 127u); if (i) assert(out[i] > out[i - 1u]); }
    }
    {   uint8_t out[8]; assert(smk_chord_notes(120u, SMK_CHORD_MAJ, 15u, 5, 8u, out) >= 1u);
        assert(smk_chord_notes(2u, SMK_CHORD_MAJ, 0u, -3, 8u, out) == 3u); }

    /* Names. */
    name(2u, SMK_CHORD_MAJ, 0u, "DM", "");
    name(2u, SMK_CHORD_MIN, 0u, "Dm", "");
    name(2u, SMK_CHORD_DIM, 0u, "Ddim", "");
    name(2u, SMK_CHORD_SUS, 0u, "Dsus", "");
    name(2u, SMK_CHORD_MAJ, SMK_EXT_7, "D", "7");
    name(2u, SMK_CHORD_MAJ, SMK_EXT_6 | SMK_EXT_9, "D", "6 9");
    name(2u, SMK_CHORD_SUS, SMK_EXT_7, "Dsus", "m7");
    name(2u, SMK_CHORD_MIN, SMK_EXT_6 | SMK_EXT_M7 | SMK_EXT_9, "Dm", "JAZZ");
    name(2u, SMK_CHORD_MAJ, 15u, "D", "WTF");
    name(3u, SMK_CHORD_NONE, 15u, "D#", "");
    name(2u, SMK_CHORD_MIN, SMK_EXT_7 | SMK_EXT_M7, "Dm", "7 M7");

    /* Secret chords: type pad pairs, only when secrets apply. */
    memset(&s, 0, sizeof s);
    smk_chord_func(&s, SMK_CH_DIM, 1u); smk_chord_func(&s, SMK_CH_SUS, 1u); is(SMK_CHORD_SUS, 0u);   /* secrets off: last pressed wins */
    smk_chord_func(&s, SMK_CH_SUS, 0u); smk_chord_func(&s, SMK_CH_DIM, 0u);
    smk_chord_func(&s, SMK_CH_SUS, 1u); smk_chord_func(&s, SMK_CH_MAJ, 1u); is(SMK_CHORD_MAJ, 0u);
    smk_chord_panic(&s); s.secrets = 1u;
    smk_chord_func(&s, SMK_CH_SUS, 1u); is(SMK_CHORD_SUS, 0u);
    smk_chord_func(&s, SMK_CH_DIM, 1u); is(SMK_CHORD_POWER, 0u);
    smk_chord_func(&s, SMK_CH_E7, 1u); is(SMK_CHORD_POWER, SMK_EXT_7);
    smk_chord_func(&s, SMK_CH_DIM, 0u); is(SMK_CHORD_SUS, SMK_EXT_7);
    smk_chord_func(&s, SMK_CH_MAJ, 1u); is(SMK_CHORD_AUG, SMK_EXT_7);
    smk_chord_func(&s, SMK_CH_MIN, 1u); is(SMK_CHORD_AUG, SMK_EXT_7);          /* MAJ+SUS is checked before MIN+SUS */
    smk_chord_func(&s, SMK_CH_MAJ, 0u); is(SMK_CHORD_MADD4, SMK_EXT_7);
    smk_chord_func(&s, SMK_CH_DIM, 1u); is(SMK_CHORD_POWER, SMK_EXT_7);        /* DIM+SUS first of all three */
    smk_chord_func(&s, SMK_CH_SUS, 0u); is(SMK_CHORD_DIM, SMK_EXT_7);          /* no pair left: the last pressed type */
    smk_chord_func(&s, SMK_CH_DIM, 0u); smk_chord_func(&s, SMK_CH_MIN, 0u); smk_chord_func(&s, SMK_CH_E7, 0u);
    /* LOCK latches a secret chord held as a pair, and a later gesture with the pair latches it too */
    smk_chord_func(&s, SMK_CH_MIN, 1u); smk_chord_func(&s, SMK_CH_SUS, 1u);
    smk_chord_func(&s, SMK_CH_LOCK, 1u); smk_chord_func(&s, SMK_CH_LOCK, 0u); is(SMK_CHORD_MADD4, 0u);
    smk_chord_func(&s, SMK_CH_MIN, 0u); smk_chord_func(&s, SMK_CH_SUS, 0u); is(SMK_CHORD_MADD4, 0u);
    tap(SMK_CH_LOCK); is(SMK_CHORD_NONE, 0u);
    tap(SMK_CH_LOCK);
    smk_chord_func(&s, SMK_CH_DIM, 1u); is(SMK_CHORD_DIM, 0u); smk_chord_func(&s, SMK_CH_SUS, 1u); is(SMK_CHORD_POWER, 0u);
    smk_chord_func(&s, SMK_CH_DIM, 0u); smk_chord_func(&s, SMK_CH_SUS, 0u); is(SMK_CHORD_POWER, 0u);
    tap(SMK_CH_E6); is(SMK_CHORD_POWER, SMK_EXT_6);
    smk_chord_func(&s, SMK_CH_MAJ, 1u); smk_chord_func(&s, SMK_CH_SUS, 1u); is(SMK_CHORD_AUG, 0u);
    smk_chord_func(&s, SMK_CH_MAJ, 0u); smk_chord_func(&s, SMK_CH_SUS, 0u);
    s.secrets = 0u; smk_chord_panic(&s); s.secrets = 1u; assert(s.secrets == 1u);   /* panic leaves the flag */
    {   /* the flag reaches Key Mode's resolve */
        smk_chord_key_t k = {0u, 0u, 0u}; uint32_t r, t, e;
        smk_chord_func(&s, SMK_CH_MAJ, 1u); smk_chord_func(&s, SMK_CH_SUS, 1u); smk_chord_resolve(&s, &k, 62u, &r, &t, &e);
        assert(r == 62u && t == SMK_CHORD_AUG && e == 0u);
        s.secrets = 0u; smk_chord_resolve(&s, &k, 62u, &r, &t, &e); assert(t == SMK_CHORD_SUS);
    }
    memset(&s, 0, sizeof s);
    notes(60u, SMK_CHORD_POWER, 0u, 0, 8u, (const uint8_t[]){60, 67, 72}, 3u);
    notes(60u, SMK_CHORD_AUG, 0u, 0, 8u, (const uint8_t[]){60, 64, 68}, 3u);
    notes(60u, SMK_CHORD_MADD4, 0u, 0, 8u, (const uint8_t[]){60, 63, 65}, 3u);
    notes(60u, SMK_CHORD_POWER, SMK_EXT_7, 0, 8u, (const uint8_t[]){60, 67, 70, 72}, 4u);
    notes(60u, SMK_CHORD_POWER, SMK_EXT_7, 0, 3u, (const uint8_t[]){60, 67, 70}, 3u);      /* over the limit: the octave goes first */
    notes(60u, SMK_CHORD_POWER, 0u, 0, 2u, (const uint8_t[]){60, 67}, 2u);
    notes(60u, SMK_CHORD_MADD4, SMK_EXT_7, 0, 3u, (const uint8_t[]){60, 63, 65}, 3u);
    notes(60u, SMK_CHORD_MAJ, 0u, 0, 2u, (const uint8_t[]){60, 64}, 2u);
    for (uint32_t ty = SMK_CHORD_DIM; ty <= SMK_CHORD_MADD4; ++ty)
        for (int32_t r = 0; r < 128; r += 7) for (int32_t v = -12; v <= 12; ++v) for (uint32_t m = 1u; m <= 8u; ++m) {
            uint8_t out[8]; uint32_t c = smk_chord_notes((uint32_t)r, ty, 15u, v, m, out);
            assert(c >= 1u && c <= m);
            for (uint32_t i = 0u; i < c; ++i) { assert(out[i] <= 127u); if (i) assert(out[i] > out[i - 1u]); }
        }
    name(2u, SMK_CHORD_POWER, 0u, "D5", "");
    name(2u, SMK_CHORD_AUG, 0u, "D+", "");
    name(2u, SMK_CHORD_MADD4, 0u, "Dm", "add4");
    name(2u, SMK_CHORD_MADD4, SMK_EXT_7, "Dm", "add4 7");
    name(2u, SMK_CHORD_MADD4, SMK_EXT_6 | SMK_EXT_9, "Dm", "add4 6 9");
    name(2u, SMK_CHORD_MADD4, SMK_EXT_6 | SMK_EXT_M7 | SMK_EXT_9, "Dm", "add4 JAZZ");
    name(2u, SMK_CHORD_MADD4, 15u, "Dm", "add4 WTF");
    name(2u, SMK_CHORD_POWER, SMK_EXT_7, "D5", "7");
    name(2u, SMK_CHORD_AUG, 15u, "D+", "WTF");

    /* Pure play-style helpers. */
    {
        uint8_t a[8], r[8]; uint32_t na, nr;
        smk_notes_diff((const uint8_t[]){60, 64, 67}, 3u, (const uint8_t[]){60, 64, 67, 70}, 4u, a, &na, r, &nr);
        assert(na == 1u && a[0] == 70u && nr == 0u);
        smk_notes_diff((const uint8_t[]){60, 64, 67, 70}, 4u, (const uint8_t[]){60, 63, 67}, 3u, a, &na, r, &nr);
        assert(na == 1u && a[0] == 63u && nr == 2u && r[0] == 64u && r[1] == 70u);
        smk_notes_diff((const uint8_t[]){60}, 1u, (const uint8_t[]){60}, 1u, a, &na, r, &nr); assert(!na && !nr);
        smk_notes_diff(a, 0u, (const uint8_t[]){60, 64}, 2u, a, &na, r, &nr); assert(na == 2u && !nr);
    }
    {
        smk_chord_t z; memset(&z, 0, sizeof z);
        smk_chord_key_t kn = {0u, 0u, 0u}, km = {1u, 0u, 0u};
        uint32_t r, t, e;
        /* LOCK off: a type press re-chords, keeps the key's extensions; a single note takes the held extension pads */
        smk_chord_func(&z, SMK_CH_MIN, 1u);
        assert(smk_chord_adv_edit(&z, &kn, SMK_CH_MIN, 1u, 60u, 60u, SMK_CHORD_MAJ, SMK_EXT_7, &r, &t, &e) && r == 60u && t == SMK_CHORD_MIN && e == SMK_EXT_7);
        assert(!smk_chord_adv_edit(&z, &kn, SMK_CH_MIN, 1u, 60u, 60u, SMK_CHORD_MIN, SMK_EXT_7, &r, &t, &e));   /* nothing changes */
        assert(!smk_chord_adv_edit(&z, &kn, SMK_CH_MIN, 0u, 60u, 60u, SMK_CHORD_MAJ, 0u, &r, &t, &e));          /* a release does nothing */
        assert(smk_chord_adv_edit(&z, &kn, SMK_CH_MIN, 1u, 62u, 62u, SMK_CHORD_NONE, 0u, &r, &t, &e) && r == 62u && t == SMK_CHORD_MIN && e == 0u);
        assert(smk_chord_adv_edit(&z, &kn, SMK_CH_MIN, 1u, 62u, 61u, SMK_CHORD_SUS, 0u, &r, &t, &e) && r == 62u);   /* the key's own note is the root */
        smk_chord_func(&z, SMK_CH_E9, 1u);
        assert(smk_chord_adv_edit(&z, &kn, SMK_CH_E9, 1u, 60u, 60u, SMK_CHORD_MIN, 0u, &r, &t, &e) && t == SMK_CHORD_MIN && e == SMK_EXT_9);
        assert(smk_chord_adv_edit(&z, &kn, SMK_CH_E9, 1u, 60u, 60u, SMK_CHORD_MIN, SMK_EXT_9 | SMK_EXT_6, &r, &t, &e) && e == SMK_EXT_6);
        assert(!smk_chord_adv_edit(&z, &kn, SMK_CH_E9, 1u, 60u, 60u, SMK_CHORD_NONE, 0u, &r, &t, &e));          /* single note: no extension */
        assert(!smk_chord_adv_edit(&z, &kn, SMK_CH_LOCK, 1u, 60u, 60u, SMK_CHORD_MIN, 0u, &r, &t, &e));
        /* secrets */
        smk_chord_panic(&z); z.secrets = 1u;
        smk_chord_func(&z, SMK_CH_DIM, 1u); smk_chord_func(&z, SMK_CH_SUS, 1u);
        assert(smk_chord_adv_edit(&z, &kn, SMK_CH_SUS, 1u, 60u, 60u, SMK_CHORD_DIM, SMK_EXT_6, &r, &t, &e) && t == SMK_CHORD_POWER && e == SMK_EXT_6);
        /* LOCK on: every edge gives the latched chord, NONE goes back to a single note, Key Mode resolves */
        smk_chord_panic(&z); smk_chord_func(&z, SMK_CH_LOCK, 1u);
        assert(!smk_chord_adv_edit(&z, &kn, SMK_CH_MAJ, 1u, 60u, 60u, SMK_CHORD_NONE, 0u, &r, &t, &e));
        smk_chord_func(&z, SMK_CH_MAJ, 1u);
        assert(smk_chord_adv_edit(&z, &kn, SMK_CH_MAJ, 1u, 62u, 62u, SMK_CHORD_NONE, 0u, &r, &t, &e) && r == 62u && t == SMK_CHORD_MAJ);
        assert(smk_chord_adv_edit(&z, &kn, SMK_CH_MAJ, 1u, 62u, 62u, SMK_CHORD_MIN, 0u, &r, &t, &e) && t == SMK_CHORD_MAJ);
        smk_chord_func(&z, SMK_CH_MAJ, 0u);
        smk_chord_func(&z, SMK_CH_MAJ, 1u);                     /* same type again: off on release */
        assert(!smk_chord_adv_edit(&z, &kn, SMK_CH_MAJ, 1u, 62u, 62u, SMK_CHORD_MAJ, 0u, &r, &t, &e));
        smk_chord_func(&z, SMK_CH_MAJ, 0u);
        assert(smk_chord_adv_edit(&z, &kn, SMK_CH_MAJ, 0u, 62u, 62u, SMK_CHORD_MAJ, 0u, &r, &t, &e) && t == SMK_CHORD_NONE && r == 62u);
        assert(smk_chord_adv_edit(&z, &km, SMK_CH_MAJ, 0u, 62u, 62u, SMK_CHORD_MAJ, 0u, &r, &t, &e) && t == SMK_CHORD_MIN);   /* Key Mode: D minor */
    }
    return 0;
}
