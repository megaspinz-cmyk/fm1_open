/* RetroPoly FM-1 port v0.2 - state + mapping only.
 * Sound is made by the FM1 Open engine. This file never triggers notes
 * itself (MIDI already reaches the engine), so there is no double-trigger.
 * Control task only: every call below edits the engine through groove_*.
 * Standard C + FM1 Open headers. No Arduino, TFT_eSPI, XPT2046 or ESP32. */
#ifndef RETROPOLY_FM1_H
#define RETROPOLY_FM1_H
#include <stdint.h>

enum retropoly_mode { RP_BEATS, RP_SAMPLER, RP_KEYS, RP_XY, RP_ARP, RP_ZEN, RP_MODES };

void retropoly_init(void);
void retropoly_set_mode(unsigned mode);
const char *retropoly_mode_name(void);
int retropoly_track_for_channel(unsigned ch);          /* 0..15 -> track 0..7, or -1 */
void retropoly_midi_note_on(unsigned ch, unsigned note, unsigned vel);
void retropoly_midi_note_off(unsigned ch, unsigned note, unsigned vel);
/* k 0..4 = K1 cutoff, K2 resonance, K3 attack / XY-X, K4 decay / XY-Y, K5 volume.
 * delta = signed encoder detents (the FM-1 has encoders, not absolute pots). */
void retropoly_knob(unsigned k, int delta);
void retropoly_set_bpm(unsigned bpm);                   /* 30..300 */
void retropoly_select_voice(unsigned track, unsigned program); /* DX7 program 0..127 */
void retropoly_select_sample(unsigned pad);             /* sampler pad 0..7, plays track 8 sampler */
void retropoly_fx(unsigned reverb_on, unsigned delay_on); /* per-track sends, current track */
void retropoly_tick(void);                              /* call every 1 ms from the control loop */
#endif
