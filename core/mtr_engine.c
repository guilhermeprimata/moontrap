/* MOONTRAP Top-Level Portable Audio Engine (mtr_core) */
#include "mtr/engine.h"
#include <string.h>

void mtr_project_init_default(mtr_project_t *proj)
{
    if (!proj) return;
    memset(proj, 0, sizeof(*proj));
    proj->magic        = MTR_PROJECT_MAGIC;
    proj->version      = MTR_FORMAT_VERSION;
    proj->bpm          = 140u; /* Iconic 94 BPM West Coast Hip-Hop pocket */
    proj->swing        = 50u; /* Subtle MPC groove */
    proj->chaos        = 35u; /* Creative sweet spot */
    proj->style        = MTR_STYLE_WESTCOAST;
    proj->root_pc      = 5u;  /* D Dorian / Minor */
    proj->scale        = MTR_SCALE_AEOLIAN;
    proj->active_scene = 0u;
    proj->auto_mode    = 0u;
    proj->sidechain    = 38u;
    proj->rng_seed     = 0x19940913u;

    /* Track defaults: 16 steps, balanced punchy mix */
    static const uint8_t k_def_vol[MTR_NUM_TRACKS] = { 92u, 88u, 76u, 72u };
    static const uint8_t k_def_pr[MTR_NUM_TRACKS]  = {
        MTR_KIT_WESTCOAST_94, MTR_BASS_WEST_MOOG, MTR_MID_BARK_TINE, MTR_HI_GFUNK_WHISTLE
    };
    for (uint8_t t = 0u; t < MTR_NUM_TRACKS; ++t) {
        proj->tracks[t].preset = k_def_pr[t];
        mtr_preset_defaults(t, k_def_pr[t], proj->tracks[t].p);
        proj->tracks[t].volume = k_def_vol[t];
        proj->tracks[t].pan    = 0;
        proj->tracks[t].mute   = 0u;
        proj->tracks[t].solo   = 0u;
        proj->tracks[t].length = 32u;
        proj->tracks[t].chop_mix = 100u; /* Ready for instant 27-key CHOP performance! */
    }

    /* Global FX defaults (clean & punchy on boot; Delay & Reverb warm light touch, Filter/Sat bypassed at 0%) */
    proj->fx.flt_cutoff = 50u;
    proj->fx.flt_res    = 22u;
    proj->fx.flt_tone   = 25u;
    proj->fx.flt_mix    = 0u;   /* Auto-bypass OFF */

    proj->fx.sat_drive  = 34u;
    proj->fx.sat_mode   = 0u;   /* Tape */
    proj->fx.sat_color  = 68u;
    proj->fx.sat_mix    = 18u;  /* Subtle Hip-Hop warmth */

    proj->fx.dly_div    = 1u;   /* 1/8 note */
    proj->fx.dly_fb     = 32u;
    proj->fx.dly_tone   = 55u;
    proj->fx.dly_mix    = 12u;   /* Auto-bypass OFF until dialed in */

    proj->fx.rev_decay  = 46u;
    proj->fx.rev_damp   = 58u;
    proj->fx.rev_size   = 50u;
    proj->fx.rev_mix    = 14u;  /* Light studio room glue */

    /* Populate initial West Coast 90s Hip-Hop showcase groove */
    uint32_t seed = proj->rng_seed;
    mtr_gen_full_beat(proj, &seed);
    proj->bpm = 140u;
    proj->swing = 50u;
    proj->rng_seed = seed;
}

void mtr_engine_init(mtr_engine_t *eng, uint32_t sample_rate)
{
    if (!eng) return;
    memset(eng, 0, sizeof(*eng));
    eng->sr = (sample_rate >= 8000u && sample_rate <= 96000u) ? sample_rate : 44118u;
    eng->rng = 0x9021094u;

    mtr_spsc_init(&eng->cmd_q);
    mtr_project_init_default(&eng->project);
    mtr_analyze_harmony(&eng->project, &eng->harmony);

    float sr = (float)eng->sr;
    mtr_drums_init(&eng->drums, sr);
    mtr_bass_init(&eng->bass, sr);
    mtr_mid_init(&eng->mid, sr);
    mtr_hi_init(&eng->hi, sr);
    mtr_mixer_fx_init(&eng->mixer, sr);
    mtr_seq_init(&eng->seq, sr);
    mtr_seq_sync_tempo(&eng->seq, &eng->project);
}

void mtr_engine_sync_params(mtr_engine_t *eng)
{
    if (!eng) return;
    mtr_seq_sync_tempo(&eng->seq, &eng->project);
}

static void handle_midi_byte(mtr_engine_t *eng, uint8_t b)
{
    if (b == 0xFAu) { /* MIDI Start */
        mtr_seq_start(&eng->seq, &eng->project);
    } else if (b == 0xFCu) { /* MIDI Stop */
        mtr_seq_stop(&eng->seq, &eng->bass, &eng->mid, &eng->hi);
    } else if (b == 0xFBu) { /* MIDI Continue */
        eng->seq.playing = true;
    }
}

static void drain_commands(mtr_engine_t *eng)
{
    mtr_msg_t msg;
    while (mtr_spsc_pop(&eng->cmd_q, &msg)) {
        switch (msg.type) {
        case MTR_CMD_PLAY_TOGGLE:
            if (eng->seq.playing) {
                mtr_seq_stop(&eng->seq, &eng->bass, &eng->mid, &eng->hi);
                mtr_chop_set_keys(&eng->mixer.chop, 0u, 255u, 255u);
            } else {
                mtr_seq_start(&eng->seq, &eng->project);
            }
            break;
        case MTR_CMD_NOTE_ON: {
            uint8_t trk = msg.a % MTR_NUM_TRACKS;
            uint8_t note = msg.b;
            uint8_t vel = msg.c ? msg.c : 104u;
            if (trk == MTR_TRK_DRUMS) {
                uint8_t mask = (uint8_t)(1u << (note % MTR_NUM_DRUM_VOICES));
                mtr_drums_trigger(&eng->drums, mask, vel, 0u, &eng->project.tracks[MTR_TRK_DRUMS]);
            } else if (trk == MTR_TRK_BASS) {
                mtr_bass_note_on(&eng->bass, note, vel, false, &eng->project.tracks[MTR_TRK_BASS]);
            } else if (trk == MTR_TRK_MID) {
                mtr_mid_note_on(&eng->mid, note, vel, MTR_CHORD_MIN7_A, &eng->project.tracks[MTR_TRK_MID]);
            } else {
                mtr_hi_note_on(&eng->hi, note, vel, false, &eng->project.tracks[MTR_TRK_HI]);
            }
            break;
        }
        case MTR_CMD_NOTE_OFF: {
            uint8_t trk = msg.a % MTR_NUM_TRACKS;
            if (trk == MTR_TRK_BASS) mtr_bass_note_off(&eng->bass);
            else if (trk == MTR_TRK_MID) mtr_mid_all_notes_off(&eng->mid);
            else if (trk == MTR_TRK_HI) mtr_hi_all_notes_off(&eng->hi);
            break;
        }
        case MTR_CMD_PANIC:
            mtr_bass_note_off(&eng->bass);
            mtr_mid_all_notes_off(&eng->mid);
            mtr_hi_all_notes_off(&eng->hi);
            mtr_chop_set_keys(&eng->mixer.chop, 0u, 255u, 255u);
            memset(eng->mixer.dly_buf_l, 0, sizeof(eng->mixer.dly_buf_l));
            memset(eng->mixer.dly_buf_r, 0, sizeof(eng->mixer.dly_buf_r));
            memset(eng->mixer.rev_b0, 0, sizeof(eng->mixer.rev_b0));
            memset(eng->mixer.rev_b1, 0, sizeof(eng->mixer.rev_b1));
            memset(eng->mixer.rev_b2, 0, sizeof(eng->mixer.rev_b2));
            memset(eng->mixer.rev_b3, 0, sizeof(eng->mixer.rev_b3));
            memset(eng->mixer.rev_lp, 0, sizeof(eng->mixer.rev_lp));
            mtr_svf_reset(&eng->mixer.flt_l);
            mtr_svf_reset(&eng->mixer.flt_r);
            break;
        case MTR_CMD_MIDI_BYTE:
            handle_midi_byte(eng, msg.a);
            break;
        case MTR_CMD_CHOP_KEYS:
            mtr_chop_set_keys(&eng->mixer.chop, (uint32_t)msg.i32, msg.a, msg.b);
            break;
        default:
            break;
        }
    }
}

void mtr_engine_process(mtr_engine_t *eng, float *out_lr, uint32_t frames)
{
    if (!eng || !out_lr || frames == 0u) return;
    drain_commands(eng);

    uint32_t done = 0u;
    while (done < frames) {
        uint32_t chunk = frames - done;
        if (chunk > MTR_MAX_BLOCK_FRAMES) chunk = MTR_MAX_BLOCK_FRAMES;

        /* Sub-block sample-accurate stepping: split at next step OR pending microtiming/roll edge! */
        uint32_t sub = chunk;
        if (eng->seq.playing) {
            if (eng->seq.sample_in_step == 0u) {
                mtr_seq_tick_sample(&eng->seq, &eng->project, &eng->drums, &eng->bass, &eng->mid, &eng->hi, &eng->rng);
                uint32_t rem = (eng->seq.cur_step_len_samples > eng->seq.sample_in_step)
                               ? (eng->seq.cur_step_len_samples - eng->seq.sample_in_step) : 1u;
                if (eng->seq.pend_drum_rem > 0u && eng->seq.pend_drum_rem < rem) rem = eng->seq.pend_drum_rem;
                if (sub > rem) sub = rem;
                eng->seq.sample_in_step += (sub - 1u);
                if (eng->seq.sample_in_step >= eng->seq.cur_step_len_samples) {
                    eng->seq.sample_in_step = 0u;
                }
            } else {
                uint32_t rem = (eng->seq.cur_step_len_samples > eng->seq.sample_in_step)
                               ? (eng->seq.cur_step_len_samples - eng->seq.sample_in_step) : 1u;
                if (eng->seq.pend_drum_rem > 0u && eng->seq.pend_drum_rem < rem) rem = eng->seq.pend_drum_rem;
                if (sub > rem) sub = rem;
                eng->seq.sample_in_step += sub;
                if (eng->seq.sample_in_step >= eng->seq.cur_step_len_samples) {
                    eng->seq.sample_in_step = 0u;
                }
            }
        }

        /* Render all 4 tracks into static scratch buffers */
        mtr_drums_process(&eng->drums, &eng->project.tracks[MTR_TRK_DRUMS],
                          eng->buf_l[MTR_TRK_DRUMS], eng->buf_r[MTR_TRK_DRUMS], sub);
        mtr_bass_process(&eng->bass, &eng->project.tracks[MTR_TRK_BASS],
                         eng->buf_l[MTR_TRK_BASS], sub);
        /* Bass is strict mono below 120 Hz -> share identical L/R pointer! */
        mtr_mid_process(&eng->mid, &eng->project.tracks[MTR_TRK_MID],
                        eng->buf_l[MTR_TRK_MID], eng->buf_r[MTR_TRK_MID], sub);
        mtr_hi_process(&eng->hi, &eng->project.tracks[MTR_TRK_HI],
                       eng->buf_l[MTR_TRK_HI], eng->buf_r[MTR_TRK_HI], sub);

        const float *in_l[MTR_NUM_TRACKS] = {
            eng->buf_l[MTR_TRK_DRUMS], eng->buf_l[MTR_TRK_BASS],
            eng->buf_l[MTR_TRK_MID],   eng->buf_l[MTR_TRK_HI]
        };
        const float *in_r[MTR_NUM_TRACKS] = {
            eng->buf_r[MTR_TRK_DRUMS], eng->buf_l[MTR_TRK_BASS], /* mono bass */
            eng->buf_r[MTR_TRK_MID],   eng->buf_r[MTR_TRK_HI]
        };

        mtr_mixer_fx_process(&eng->mixer, &eng->project, in_l, in_r,
                             eng->drums.kick_env_out, &out_lr[done * 2u], sub);
        if (eng->seq.playing) {
            mtr_seq_advance_pending(&eng->seq, &eng->project, &eng->drums, sub);
        }
        done += sub;
    }
}

bool mtr_engine_post_play_toggle(mtr_engine_t *eng)
{
    if (!eng) return false;
    mtr_msg_t m = { .type = MTR_CMD_PLAY_TOGGLE };
    return mtr_spsc_push(&eng->cmd_q, &m);
}

bool mtr_engine_post_note(mtr_engine_t *eng, uint8_t track_id, uint8_t midi_note, uint8_t vel, bool on)
{
    if (!eng) return false;
    mtr_msg_t m = { .type = (uint8_t)(on ? MTR_CMD_NOTE_ON : MTR_CMD_NOTE_OFF), .a = track_id, .b = midi_note, .c = vel };
    return mtr_spsc_push(&eng->cmd_q, &m);
}

bool mtr_engine_post_midi_byte(mtr_engine_t *eng, uint8_t byte)
{
    if (!eng) return false;
    mtr_msg_t m = { .type = MTR_CMD_MIDI_BYTE, .a = byte };
    return mtr_spsc_push(&eng->cmd_q, &m);
}

bool mtr_engine_post_panic(mtr_engine_t *eng)
{
    if (!eng) return false;
    mtr_msg_t m = { .type = MTR_CMD_PANIC };
    return mtr_spsc_push(&eng->cmd_q, &m);
}

bool mtr_engine_post_chop_keys(mtr_engine_t *eng, uint32_t key_mask, uint8_t white_idx, uint8_t black_idx)
{
    if (!eng) return false;
    mtr_msg_t m = { .type = MTR_CMD_CHOP_KEYS, .a = white_idx, .b = black_idx, .i32 = (int32_t)key_mask };
    return mtr_spsc_push(&eng->cmd_q, &m);
}

size_t mtr_engine_pop_midi_tx(mtr_engine_t *eng, uint8_t *dst, size_t max_len)
{
    if (!eng || !dst || max_len == 0u) return 0u;
    size_t n = 0u;
    while (n < max_len && eng->seq.midi_tx_r != eng->seq.midi_tx_w) {
        dst[n++] = eng->seq.midi_tx_buf[eng->seq.midi_tx_r];
        eng->seq.midi_tx_r = (uint8_t)((eng->seq.midi_tx_r + 1u) & 31u);
    }
    return n;
}
