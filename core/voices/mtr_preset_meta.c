/* MOONTRAP Preset Metadata — 4 Tracks x 18 Curated Trap & UK/NY Drill Presets (72 total) */
#include "mtr/voices.h"

static const char *k_trk_names[MTR_NUM_TRACKS] = {
    "1:TRPDRM", "2:SUB808", "3:FMBELL", "4:DRKPAD"
};

static const char *k_trk_short[MTR_NUM_TRACKS] = {
    "DRM", "808", "BEL", "PAD"
};

static const char *k_presets[MTR_NUM_TRACKS][MTR_NUM_PRESETS] = {
    {
        "CLASSIC TRP",  "UK DRILL KT",  "MELODIC TRP",  "SPACE MINML",  "ATLANTA 808",  "NY DRILL KT",
        "DARK CLAP K",  "METAL DRILL",  "SOFT TRAP K",  "DRY SNARE K",  "HEAVY PUNCH",  "SLIDE DRILL",
        "ROLLS 32 KT",  "GHOST DRILL",  "CLOUD TRAP",   "MINIMAL 150",  "HARD 808 KT",  "CHROME HAT"
    },
    {
        "808 DROP 12",  "DRILL GLIDE",  "CLEAN 808",    "HOLLOW SUB",   "DISTORT 808",  "LONG 808",
        "SLAP 808",     "NY SLIDE 808", "PURE SUB 808", "SHORT 808",    "CLIP 808",     "OCTAVE GLD",
        "ZAYTOVEN 808", "UK 2-OCT GLD", "WARM TRI 808", "PUNCH SUB",    "RAGE 808",     "DEEP F1 808"
    },
    {
        "FM BELL 3.5",  "MUTED 1.5 K",  "DARK PIANO",   "GLASS 5.01",   "MUSIC BOX",    "HAUNT PLUCK",
        "TRAP CHIME",   "LOFI KEYS",    "GRAND DARK",   "CRYSTAL FM",   "ICE BELL",     "SYNTH HARP",
        "CHURCH BELL",  "TAPE KEYS",    "FELT PIANO",   "SHARD BELL",   "SINISTER FM",  "PLUCK BELL"
    },
    {
        "DARK 5TH LP",  "MONO DRONE",   "WIDE PAD",     "AIR SINE",     "FOG ATMOS",    "SHADOW CHOIR",
        "SUB 5TH PAD",  "BEATING DRN",  "CINEMA PAD",   "GHOST BREATH", "NIGHT WASH",   "DARK STRINGS",
        "OMINOUS LP",   "DETUNE DRONE", "SLOW SWELL",   "HIGH EERIE",   "DRILL ATMOS",  "VOID PAD"
    }
};

static const char *k_param_labels[MTR_NUM_TRACKS][4] = {
    { "TUNE", "DCAY", "PNCH", "GRIT" },
    { "CUTF", "GLID", "DRIV", "DCAY" },
    { "CUTF", "FM  ", "DCAY", "DARK" },
    { "CUTF", "DRFT", "ATK ", "AIR " }
};

static const uint8_t k_preset_def[MTR_NUM_TRACKS][MTR_NUM_PRESETS][4] = {
    /* T1: Trap/Drill Drums */
    {
        { 50u, 38u, 84u, 26u }, { 56u, 32u, 88u, 34u }, { 46u, 46u, 74u, 18u },
        { 52u, 28u, 80u, 22u }, { 48u, 42u, 86u, 30u }, { 58u, 30u, 90u, 38u },
        { 46u, 40u, 82u, 36u }, { 60u, 28u, 86u, 42u }, { 44u, 50u, 70u, 16u },
        { 54u, 26u, 84u, 28u }, { 48u, 36u, 92u, 44u }, { 56u, 34u, 88u, 32u },
        { 52u, 30u, 86u, 24u }, { 62u, 28u, 84u, 40u }, { 42u, 54u, 68u, 20u },
        { 50u, 24u, 78u, 26u }, { 46u, 38u, 94u, 48u }, { 58u, 32u, 82u, 30u }
    },
    /* T2: Monophonic Glide 808 */
    {
        { 54u, 36u, 44u, 84u }, { 62u, 74u, 62u, 80u }, { 40u, 28u, 18u, 88u },
        { 48u, 22u, 34u, 62u }, { 68u, 44u, 76u, 82u }, { 46u, 32u, 38u, 94u },
        { 58u, 40u, 52u, 76u }, { 64u, 82u, 66u, 78u }, { 36u, 24u, 14u, 86u },
        { 50u, 20u, 36u, 56u }, { 72u, 38u, 84u, 80u }, { 60u, 86u, 58u, 84u },
        { 56u, 34u, 48u, 78u }, { 66u, 90u, 64u, 82u }, { 44u, 30u, 26u, 84u },
        { 52u, 26u, 44u, 66u }, { 76u, 48u, 88u, 76u }, { 42u, 38u, 32u, 90u }
    },
    /* T3: Dark Bell & Piano */
    {
        { 72u, 66u, 74u, 32u }, { 50u, 44u, 58u, 48u }, { 62u, 52u, 70u, 36u },
        { 78u, 74u, 68u, 28u }, { 74u, 60u, 64u, 34u }, { 56u, 48u, 52u, 44u },
        { 76u, 70u, 78u, 26u }, { 46u, 38u, 62u, 56u }, { 58u, 48u, 74u, 40u },
        { 82u, 78u, 72u, 22u }, { 80u, 68u, 66u, 30u }, { 64u, 54u, 56u, 38u },
        { 68u, 72u, 82u, 36u }, { 48u, 42u, 66u, 52u }, { 54u, 44u, 72u, 44u },
        { 84u, 80u, 64u, 24u }, { 66u, 76u, 70u, 42u }, { 70u, 58u, 50u, 34u }
    },
    /* T4: Dark Pad */
    {
        { 36u, 34u, 74u, 38u }, { 42u, 48u, 80u, 32u }, { 48u, 40u, 86u, 54u },
        { 62u, 36u, 78u, 68u }, { 38u, 44u, 84u, 48u }, { 46u, 52u, 82u, 42u },
        { 32u, 38u, 78u, 36u }, { 44u, 56u, 84u, 34u }, { 52u, 46u, 88u, 58u },
        { 66u, 32u, 80u, 74u }, { 34u, 48u, 86u, 52u }, { 50u, 50u, 82u, 44u },
        { 30u, 40u, 80u, 40u }, { 46u, 60u, 82u, 36u }, { 54u, 42u, 90u, 60u },
        { 68u, 38u, 76u, 78u }, { 40u, 52u, 84u, 50u }, { 36u, 46u, 88u, 46u }
    }
};

const char *mtr_track_name(uint8_t track_id) { return k_trk_names[track_id % MTR_NUM_TRACKS]; }
const char *mtr_track_short(uint8_t track_id) { return k_trk_short[track_id % MTR_NUM_TRACKS]; }
const char *mtr_preset_name(uint8_t track_id, uint8_t preset_idx) { return k_presets[track_id % MTR_NUM_TRACKS][preset_idx % MTR_NUM_PRESETS]; }
const char *mtr_param_label(uint8_t track_id, uint8_t param_idx) { return k_param_labels[track_id % MTR_NUM_TRACKS][param_idx & 3u]; }
void mtr_preset_defaults(uint8_t track_id, uint8_t preset_idx, uint8_t out_p[4])
{
    uint8_t t = track_id % MTR_NUM_TRACKS;
    uint8_t pr = preset_idx % MTR_NUM_PRESETS;
    for (uint8_t i = 0u; i < 4u; ++i) out_p[i] = k_preset_def[t][pr][i];
}
