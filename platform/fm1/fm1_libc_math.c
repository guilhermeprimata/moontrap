/* Freestanding C11 math & minimal libc for M-VAVE FM-1 (JieLi pi32v2) */
#include <stdarg.h>
#include <stddef.h>
#include <stdint.h>

size_t strlen(const char *s)
{
    size_t n = 0u;
    if (!s) return 0u;
    while (s[n]) n++;
    return n;
}

static void put_ch(char *buf, size_t size, size_t *pos, char c)
{
    if (*pos + 1u < size) buf[*pos] = c;
    (*pos)++;
}

static void put_str(char *buf, size_t size, size_t *pos, const char *s)
{
    if (!s) s = "(null)";
    while (*s) put_ch(buf, size, pos, *s++);
}

static void put_int(char *buf, size_t size, size_t *pos, int v, int width)
{
    char tmp[16];
    int n = 0;
    int neg = 0;
    uint32_t u;
    if (v < 0) { neg = 1; u = (uint32_t)(-(int64_t)v); }
    else       { u = (uint32_t)v; }
    do {
        tmp[n++] = (char)('0' + (u % 10u));
        u /= 10u;
    } while (u && n < 15);
    int total = n + neg;
    while (total < width) { put_ch(buf, size, pos, ' '); total++; }
    if (neg) put_ch(buf, size, pos, '-');
    while (n > 0) put_ch(buf, size, pos, tmp[--n]);
}

int snprintf(char *buf, size_t size, const char *fmt, ...)
{
    va_list ap;
    va_start(ap, fmt);
    size_t pos = 0u;
    while (*fmt) {
        if (*fmt != '%') {
            put_ch(buf, size, &pos, *fmt++);
            continue;
        }
        fmt++;
        int width = 0;
        while (*fmt >= '0' && *fmt <= '9') {
            width = width * 10 + (*fmt - '0');
            fmt++;
        }
        if (*fmt == '%') {
            put_ch(buf, size, &pos, '%');
            fmt++;
        } else if (*fmt == 's') {
            put_str(buf, size, &pos, va_arg(ap, const char *));
            fmt++;
        } else if (*fmt == 'd' || *fmt == 'i') {
            put_int(buf, size, &pos, va_arg(ap, int), width);
            fmt++;
        } else if (*fmt == 'u') {
            put_int(buf, size, &pos, (int)va_arg(ap, unsigned int), width);
            fmt++;
        } else if (*fmt) {
            put_ch(buf, size, &pos, *fmt++);
        }
    }
    if (size > 0u) {
        buf[(pos < size) ? pos : (size - 1u)] = '\0';
    }
    va_end(ap);
    return (int)pos;
}

float fabsf(float x) { return (x < 0.0f) ? -x : x; }
float fmaxf(float a, float b) { return (a > b) ? a : b; }

float floorf(float x)
{
    int32_t i = (int32_t)x;
    return (x < (float)i) ? (float)(i - 1) : (float)i;
}

float sqrtf(float x)
{
    if (x <= 0.0f) return 0.0f;
    union { float f; uint32_t u; } v = { x };
    v.u = 0x1FBD1DF5u + (v.u >> 1);
    float y = v.f;
    y = 0.5f * (y + x / y);
    y = 0.5f * (y + x / y);
    y = 0.5f * (y + x / y);
    return y;
}

float sinf(float x)
{
    const float two_pi = 6.28318530718f;
    const float pi     = 3.14159265359f;
    x -= two_pi * floorf((x + pi) / two_pi);
    float x2 = x * x;
    /* 9th-order minimax/Taylor accurate across [-pi, pi] */
    return x * (1.0f - x2 * (0.16666667f - x2 * (0.008333331f - x2 * (0.000198409f - x2 * 2.7526e-6f))));
}

float cosf(float x)
{
    return sinf(x + 1.57079632679f);
}

float tanf(float x)
{
    float c = cosf(x);
    if (fabsf(c) < 1e-5f) c = (c >= 0.0f) ? 1e-5f : -1e-5f;
    return sinf(x) / c;
}

float expf(float x)
{
    if (x < -80.0f) return 0.0f;
    if (x > 80.0f)  x = 80.0f;
    /* exp(x) = 2^(x / ln2) = 2^k * 2^f */
    float z = x * 1.44269504089f;
    int32_t k = (int32_t)floorf(z);
    float f = z - (float)k;
    /* 2^f polynomial on [0, 1] */
    float p = 1.0f + f * (0.69314718f + f * (0.24022651f + f * (0.05550411f + f * 0.00961813f)));
    union { float fl; uint32_t u; } scale;
    int32_t e = k + 127;
    if (e <= 0) return 0.0f;
    if (e >= 255) e = 254;
    scale.u = (uint32_t)e << 23;
    return p * scale.fl;
}

float logf(float x)
{
    if (x <= 1e-30f) return -69.0f;
    union { float f; uint32_t u; } v = { x };
    int32_t exp2_i = (int32_t)((v.u >> 23) & 0xFFu) - 127;
    v.u = (v.u & 0x007FFFFFu) | 0x3F800000u; /* mantissa in [1, 2) */
    float m = v.f;
    float y = (m - 1.0f) / (m + 1.0f);
    float y2 = y * y;
    float ln_m = 2.0f * y * (1.0f + y2 * (0.33333333f + y2 * (0.2f + y2 * 0.14285714f)));
    return ln_m + (float)exp2_i * 0.69314718056f;
}

float powf(float base, float exponent)
{
    if (base <= 0.0f) return 0.0f;
    return expf(exponent * logf(base));
}
