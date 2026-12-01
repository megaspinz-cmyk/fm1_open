/* RetroPoly FM-1 port v0.2. See retropoly_fm1.h. */
#include "retropoly_fm1.h"
#include "instrument.h"

#define XY_PERIOD_MS 40U

static struct {
    uint8_t mode, track;
    uint8_t cutoff, reso, attack, decay, volume;   /* shadow values 0..127 */
    uint16_t bpm;
    uint8_t xy_x, xy_y;
    uint32_t ms;
    uint8_t sends_saved[2], sends_have;
} rp;

static const char *const names[RP_MODES] = {"BEATS", "SAMPLER", "KEYS", "XY", "ARP", "ZEN"};

static int clamp(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }
static uint8_t bump(uint8_t *v, int d) { *v = (uint8_t)clamp((int)*v + d, 0, 127); return *v; }

void retropoly_init(void)
{
    rp.mode = RP_KEYS; rp.track = 0;
    rp.cutoff = 90; rp.reso = 20; rp.attack = 10; rp.decay = 60; rp.volume = 100;
    rp.bpm = 120; rp.xy_x = rp.xy_y = 64; rp.ms = 0; rp.sends_have = 0;
}

const char *retropoly_mode_name(void) { return names[rp.mode]; }

int retropoly_track_for_channel(unsigned ch)
{
    if (ch == 9) return 7;           /* Ch 10 -> Track 8 (drums) */
    return ch < 7 ? (int)ch : -1;    /* Ch 1..7 -> Tracks 1..7 */
}

void retropoly_set_bpm(unsigned bpm)
{
    bpm = (unsigned)clamp((int)bpm, 30, 300);
    int d = (int)bpm - (int)groove_tempo_saved();
    if (d) groove_tempo_edit(d);     /* assumes 1 BPM per step: verify in emulator */
    rp.bpm = (uint16_t)bpm;
}

void retropoly_select_voice(unsigned track, unsigned program)
{
    struct groove_view v;
    if (track >= GROOVE_TRACKS || groove_source_type(track) != GROOVE_DX7) return;
    groove_get_view(track, 0, &v);
    int d = clamp((int)program, 0, 127) - (int)v.program;
    if (d) groove_control_edit(track, d, 0, 0);
}

void retropoly_select_sample(unsigned pad)
{
    /* Sampler is a drum-style source: a pad is a note. Point Track 8 at it and
     * let the panel/MIDI trigger it; we only report the note to use. */
    if (pad >= SAMPLE_DRUM_PADS) return;
    if (groove_source_type(7) != GROOVE_SAMPLE) groove_source_set(7, GROOVE_SAMPLE);
}

static void sends_zero(unsigned track)
{
    uint8_t s[2];
    groove_sends_get(track, s);
    if (!rp.sends_have) { rp.sends_saved[0] = s[0]; rp.sends_saved[1] = s[1]; rp.sends_have = 1; }
    groove_sends_edit(track, 0, -(int)s[0]);
    groove_sends_edit(track, 1, -(int)s[1]);
}

static void sends_restore(unsigned track)
{
    uint8_t s[2];
    if (!rp.sends_have) return;
    groove_sends_get(track, s);
    groove_sends_edit(track, 0, (int)rp.sends_saved[0] - (int)s[0]);
    groove_sends_edit(track, 1, (int)rp.sends_saved[1] - (int)s[1]);
    rp.sends_have = 0;
}

void retropoly_fx(unsigned reverb_on, unsigned delay_on)
{
    uint8_t s[2];
    groove_sends_get(rp.track, s);
    groove_sends_edit(rp.track, 0, (reverb_on ? 8 : 0) - (int)s[0]);
    groove_sends_edit(rp.track, 1, (delay_on ? 8 : 0) - (int)s[1]);
}

void retropoly_set_mode(unsigned mode)
{
    if (mode >= RP_MODES) return;
    if (rp.mode == RP_ZEN && mode != RP_ZEN) sends_restore(rp.track);
    rp.mode = (uint8_t)mode;
    switch (mode) {
    case RP_BEATS:   rp.track = 7; if (groove_source_type(7) != GROOVE_808) groove_source_set(7, GROOVE_808); break;
    case RP_SAMPLER: rp.track = 7; retropoly_select_sample(0); break;
    case RP_KEYS:    rp.track = 0; groove_arp_set(0, 0); break;
    case RP_XY:      rp.track = 0; break;
    case RP_ARP:     rp.track = 0; groove_arp_set(0, 1); break;
    case RP_ZEN:     rp.track = 0; groove_arp_set(0, 0); sends_zero(0);
                     groove_adsr_edit(0, 0, 80 - (int)rp.attack); rp.attack = 80; break; /* slow, clean */
    }
}

void retropoly_midi_note_on(unsigned ch, unsigned note, unsigned vel)
{ (void)note; (void)vel; int t = retropoly_track_for_channel(ch); if (t >= 0) rp.track = (uint8_t)t; }
void retropoly_midi_note_off(unsigned ch, unsigned note, unsigned vel)
{ (void)ch; (void)note; (void)vel; }

void retropoly_knob(unsigned k, int delta)
{
    unsigned t = rp.track, dx7 = groove_source_type(t) == GROOVE_DX7;
    int d = delta;
    switch (k) {
    case 0: bump(&rp.cutoff, d);   /* same call the panel's cutoff encoder uses */
            if (dx7) groove_fm_edit(t, 134, d); else groove_control_edit(t, 0, 0, d);
            break;
    case 1: bump(&rp.reso, d);
            if (groove_source_type(t) == GROOVE_303) groove_tone_edit(t, 0, BASS303_RESO, d);
            else if (dx7) groove_fm_edit(t, 135, d);          /* feedback = closest to resonance */
            break;
    case 2: if (rp.mode == RP_XY) { bump(&rp.xy_x, d); if (dx7) groove_fm_edit(t, 134, d); else groove_control_edit(t, 0, 0, d); }
            else { bump(&rp.attack, d); if (dx7) groove_adsr_edit(t, 0, d); }
            break;
    case 3: if (rp.mode == RP_XY) { bump(&rp.xy_y, d); if (dx7) groove_fm_edit(t, 135, d); else if (groove_source_type(t) == GROOVE_303) groove_tone_edit(t, 0, BASS303_RESO, d); }
            else { bump(&rp.decay, d); if (dx7) groove_adsr_edit(t, 1, d); else if (groove_source_type(t) == GROOVE_303) groove_tone_edit(t, 0, BASS303_DECAY, d); }
            break;
    case 4: bump(&rp.volume, d); groove_control_edit(t, 0, d, 0); break;
    }
}

void retropoly_tick(void)
{
    ++rp.ms;   /* reserved: XY_PERIOD_MS LFO sweep once hardware testing confirms ranges */
    (void)XY_PERIOD_MS;
}
