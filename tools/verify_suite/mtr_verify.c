/* MOONTRAP Offline Verification Suite & Hip-Hop Showcase WAV Renderer */
#include "mtr/engine.h"
#include <math.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static void write_u16(FILE *f, uint16_t v)
{
    uint8_t b[2] = { (uint8_t)(v & 0xFFu), (uint8_t)(v >> 8) };
    fwrite(b, 1u, 2u, f);
}
static void write_u32(FILE *f, uint32_t v)
{
    uint8_t b[4] = { (uint8_t)(v & 0xFFu), (uint8_t)((v >> 8) & 0xFFu),
                     (uint8_t)((v >> 16) & 0xFFu), (uint8_t)(v >> 24) };
    fwrite(b, 1u, 4u, f);
}

static bool render_scene(const char *path, mtr_style_t style, uint8_t chaos, bool all_fx_on, uint32_t secs)
{
    static mtr_engine_t eng;
    const uint32_t sr = 44118u;
    mtr_engine_init(&eng, sr);
    eng.project.style = (uint8_t)style;
    eng.project.chaos = chaos;
    uint32_t seed = 0x19940001u + (uint32_t)style * 97u;
    mtr_gen_full_beat(&eng.project, &seed);
    if (all_fx_on) {
        eng.project.fx.flt_mix = 25u;
        eng.project.fx.flt_cutoff = 42u;
        eng.project.fx.sat_mix = 30u;
        eng.project.fx.dly_mix = 22u;
        eng.project.fx.rev_mix = 20u;
    }
    mtr_engine_sync_params(&eng);
    mtr_seq_start(&eng.seq, &eng.project);

    FILE *f = fopen(path, "wb");
    if (!f) return false;
    uint32_t total_frames = sr * secs;
    uint32_t data_bytes = total_frames * 4u;
    fwrite("RIFF", 1u, 4u, f); write_u32(f, 36u + data_bytes);
    fwrite("WAVE", 1u, 4u, f);
    fwrite("fmt ", 1u, 4u, f); write_u32(f, 16u); write_u16(f, 1u); write_u16(f, 2u);
    write_u32(f, sr); write_u32(f, sr * 4u); write_u16(f, 4u); write_u16(f, 16u);
    fwrite("data", 1u, 4u, f); write_u32(f, data_bytes);

    float blk[512];
    int16_t pcm[512];
    float peak = 0.0f;
    double sq_sum = 0.0;
    uint32_t rem = total_frames;
    while (rem > 0u) {
        uint32_t n = (rem > 256u) ? 256u : rem;
        mtr_engine_process(&eng, blk, n);
        for (uint32_t i = 0u; i < n * 2u; ++i) {
            float s = blk[i];
            if (!isfinite(s)) { fclose(f); return false; }
            float a = fabsf(s);
            if (a > peak) peak = a;
            sq_sum += (double)s * (double)s;
            if (s >  1.0f) s =  1.0f;
            if (s < -1.0f) s = -1.0f;
            pcm[i] = (int16_t)(s * 32767.0f);
        }
        fwrite(pcm, sizeof(int16_t), n * 2u, f);
        rem -= n;
    }
    fclose(f);
    float rms = (float)sqrt(sq_sum / (double)(total_frames * 2u));
    printf("[WAV] %-42s peak=%.3f rms=%.3f\n", path, peak, rms);
    return (peak > 0.08f && peak <= 1.0f && rms > 0.02f);
}

int main(int argc, char **argv)
{
    const char *dir = (argc > 1) ? argv[1] : "out/verify_moontrap";
    char p1[256], p2[256], p3[256];
    snprintf(p1, sizeof(p1), "%s/moontrap_westcoast94.wav", dir);
    snprintf(p2, sizeof(p2), "%s/moontrap_boombap_chaos50.wav", dir);
    snprintf(p3, sizeof(p3), "%s/moontrap_trap_allfx.wav", dir);

    if (!render_scene(p1, MTR_STYLE_WESTCOAST, 35u, false, 8u)) return 1;
    if (!render_scene(p2, MTR_STYLE_BOOMBAP,   50u, false, 8u)) return 1;
    if (!render_scene(p3, MTR_STYLE_TRAP,      65u, true,  8u)) return 1;
    printf("MOONTRAP verify suite OK!\n");
    return 0;
}
