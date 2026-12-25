/* MOONTRAP Sample-Accurate 64-Step Sequencer with MPC 96-PPQN Swing & MIDI Clock */
#include "mtr/seq.h"
#include <string.h>

static void midi_tx_push(mtr_seq_t *seq, uint8_t b)
{
    uint8_t next = (uint8_t)((seq->midi_tx_w + 1u) & 31u);
    if (next != seq->midi_tx_r) {
        seq->midi_tx_buf[seq->midi_tx_w] = b;
        seq->midi_tx_w = next;
    }
}

void mtr_seq_init(mtr_seq_t *seq, float sr)
{
    if (!seq) return;
    memset(seq, 0, sizeof(*seq));
    seq->sr = (sr > 8000.0f) ? sr : 44118.0f;
    mtr_autojam_init(&seq->autojam);
}

void mtr_seq_sync_tempo(mtr_seq_t *seq, const mtr_project_t *proj)
{
    if (!seq || !proj) return;
    float bpm = mtr_clampf((float)proj->bpm, 60.0f, 170.0f);
    /* 16th note pair = 2 sixteenth notes = 0.5 beat = 30 / bpm seconds */
    float pair_samples = (seq->sr * 30.0f) / bpm;
    /* Authentic MPC swing (50..75%): delays ONLY even 16th steps (indices 1, 3, 5...) */
    float sw = mtr_clampf((float)proj->swing, 50.0f, 75.0f) * 0.01f;
    uint32_t s_even = (uint32_t)(pair_samples * sw + 0.5f);
    uint32_t s_odd  = (uint32_t)(pair_samples * (1.0f - sw) + 0.5f);
    if (s_even < 64u) s_even = 64u;
    if (s_odd  < 64u) s_odd  = 64u;
    seq->step_samples_even = s_even;
    seq->step_samples_odd  = s_odd;
    if (seq->cur_step_len_samples == 0u) seq->cur_step_len_samples = s_even;
}

void mtr_seq_start(mtr_seq_t *seq, const mtr_project_t *proj)
{
    if (!seq || !proj) return;
    mtr_seq_sync_tempo(seq, proj);
    seq->playing = true;
    seq->sample_in_step = 0u;
    seq->total_steps = 0u;
    seq->midi_clk_accum = 0u;
    for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
        seq->step_idx[t] = 0u;
        seq->gate_rem[t] = 0u;
    }
    seq->cur_step_len_samples = seq->step_samples_even;
    midi_tx_push(seq, 0xFAu); /* MIDI Start */
}

void mtr_seq_stop(mtr_seq_t *seq, mtr_bass_t *bass, mtr_mid_t *mid, mtr_hi_t *hi)
{
    if (!seq) return;
    seq->playing = false;
    mtr_bass_note_off(bass);
    mtr_mid_all_notes_off(mid);
    mtr_hi_all_notes_off(hi);
    midi_tx_push(seq, 0xFCu); /* MIDI Stop */
}

static uint8_t sanitize_len(uint8_t l)
{
    if (l < 4u) return 4u;
    if (l > MTR_MAX_STEPS) return MTR_MAX_STEPS;
    return l;
}

static void fire_step(mtr_seq_t *seq,
                      mtr_project_t *proj,
                      mtr_drums_t *drums,
                      mtr_bass_t *bass,
                      mtr_mid_t *mid,
                      mtr_hi_t *hi,
                      uint32_t *rng)
{
    const mtr_scene_t *sc = &proj->scenes[proj->active_scene % MTR_NUM_SCENES];

    /* Track 1: Drums */
    {
        uint8_t len = sanitize_len(proj->tracks[MTR_TRK_DRUMS].length);
        uint8_t s = seq->step_idx[MTR_TRK_DRUMS] % len;
        const mtr_drum_step_t *ds = &sc->drums[s];
        if (ds->mask != 0u) {
            mtr_drums_trigger(drums, ds->mask, ds->vel, ds->accent_mask, &proj->tracks[MTR_TRK_DRUMS]);
        }
        seq->step_idx[MTR_TRK_DRUMS] = (uint8_t)((s + 1u) % len);
    }

    /* Track 2: Bass */
    {
        uint8_t len = sanitize_len(proj->tracks[MTR_TRK_BASS].length);
        uint8_t s = seq->step_idx[MTR_TRK_BASS] % len;
        const mtr_mel_step_t *bs = &sc->bass[s];
        if ((bs->flags & 1u) && bs->note > 0u) {
            bool slide = (bs->flags & 2u) != 0u;
            mtr_bass_note_on(bass, bs->note, bs->vel, slide, &proj->tracks[MTR_TRK_BASS]);
            seq->gate_rem[MTR_TRK_BASS] = (bs->gate_len > 0u) ? bs->gate_len : 2u;
        } else if (seq->gate_rem[MTR_TRK_BASS] > 0u) {
            if (--seq->gate_rem[MTR_TRK_BASS] == 0u) {
                mtr_bass_note_off(bass);
            }
        }
        seq->step_idx[MTR_TRK_BASS] = (uint8_t)((s + 1u) % len);
    }

    /* Track 3: Mid */
    {
        uint8_t len = sanitize_len(proj->tracks[MTR_TRK_MID].length);
        uint8_t s = seq->step_idx[MTR_TRK_MID] % len;
        const mtr_mel_step_t *ms = &sc->mid[s];
        if ((ms->flags & 1u) && ms->note > 0u) {
            mtr_chord_voicing_t v = (mtr_chord_voicing_t)((ms->flags >> 4) & 0x0Fu);
            mtr_mid_note_on(mid, ms->note, ms->vel, v, &proj->tracks[MTR_TRK_MID]);
            seq->gate_rem[MTR_TRK_MID] = (ms->gate_len > 0u) ? ms->gate_len : 4u;
        } else if (seq->gate_rem[MTR_TRK_MID] > 0u) {
            if (--seq->gate_rem[MTR_TRK_MID] == 0u) {
                mtr_mid_all_notes_off(mid);
            }
        }
        seq->step_idx[MTR_TRK_MID] = (uint8_t)((s + 1u) % len);
    }

    /* Track 4: Hi */
    {
        uint8_t len = sanitize_len(proj->tracks[MTR_TRK_HI].length);
        uint8_t s = seq->step_idx[MTR_TRK_HI] % len;
        const mtr_mel_step_t *hs = &sc->hi[s];
        if ((hs->flags & 1u) && hs->note > 0u) {
            bool slide = (hs->flags & 2u) != 0u;
            mtr_hi_note_on(hi, hs->note, hs->vel, slide, &proj->tracks[MTR_TRK_HI]);
            seq->gate_rem[MTR_TRK_HI] = (hs->gate_len > 0u) ? hs->gate_len : 3u;
        } else if (seq->gate_rem[MTR_TRK_HI] > 0u) {
            if (--seq->gate_rem[MTR_TRK_HI] == 0u) {
                mtr_hi_all_notes_off(hi);
            }
        }
        seq->step_idx[MTR_TRK_HI] = (uint8_t)((s + 1u) % len);
    }

    /* Bar boundary -> Auto-Jam autonomous arrangement! */
    if (seq->total_steps > 0u && (seq->total_steps & 15u) == 0u && proj->auto_mode) {
        mtr_autojam_on_bar(&seq->autojam, proj, rng);
    }

    seq->total_steps++;
    seq->cur_step_len_samples = (seq->total_steps & 1u) ? seq->step_samples_odd : seq->step_samples_even;
}

void mtr_seq_tick_sample(mtr_seq_t *seq,
                         mtr_project_t *proj,
                         mtr_drums_t *drums,
                         mtr_bass_t *bass,
                         mtr_mid_t *mid,
                         mtr_hi_t *hi,
                         uint32_t *rng)
{
    if (!seq || !seq->playing) return;

    if (seq->sample_in_step == 0u) {
        fire_step(seq, proj, drums, bass, mid, hi, rng);
        midi_tx_push(seq, 0xF8u); /* 6 MIDI clocks per 16th note (first clock on step edge) */
    }

    seq->sample_in_step++;
    if (seq->sample_in_step >= seq->cur_step_len_samples) {
        seq->sample_in_step = 0u;
    }
}
