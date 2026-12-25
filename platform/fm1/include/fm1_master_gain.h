#ifndef FM1_MASTER_GAIN_H
#define FM1_MASTER_GAIN_H
#include <stdint.h>
/* Physical pot is increasing ADC 0..1023, with dead zones at both ends.
 * Squared response approximates an audio taper and never boosts the ceiling. */
static inline float fm1_master_gain(uint16_t raw)
{
    if (raw <= 12u || raw > 1023u) return 0.0f;
    if (raw >= 1008u) return 1.0f;
    float x=(float)(raw-12u)*(1.0f/996.0f);
    return x*x;
}
#endif
