/*
 * VCU-I tests with TI's VCU0 library routines (C2000Ware libraries/dsp/VCU, assembled from
 * source): CRC8/16/32 over a test vector, checked against bitwise CRCs computed on the
 * host. Also checks __byte() table lookups (MOVB byte addressing).
 */
#include "test.h"

#ifdef __TMS320C2000__
#include "vcu0_crc.h"
#define BYTE(p, i) __byte((int *)(p), (i))
#else
typedef uint16_t uint16;
typedef uint32_t uint32;
#define BYTE(p, i) ((((const uint16_t *)(p))[(i) >> 1] >> (((i) & 1) * 8)) & 0xFF)
#endif

static uint16_t msg[64];

static uint32_t crc_bits(uint32_t crc, int width, uint32_t poly, const uint16_t *m, int nbytes, int odd_first)
{
    uint32_t top = 1UL << (width - 1), mask = width == 32 ? 0xFFFFFFFFUL : (1UL << width) - 1;
    for(int i = 0; i < nbytes; i++) {
        int k = i + odd_first;
        uint32_t byte = (m[k >> 1] >> ((k & 1) * 8)) & 0xFF;
        crc ^= byte << (width - 8);
        for(int b = 0; b < 8; b++) {
            crc = (crc & top) ? ((crc << 1) ^ poly) : (crc << 1);
        }
        crc &= mask;
    }
    return crc;
}

static void fill(void)
{
    for(int i = 0; i < 64; i++) {
        msg[i] = (uint16_t)((2 * i) | ((2 * i + 1) << 8)) ^ (uint16_t)(i * 0x1357);
    }
}

#ifdef __TMS320C2000__
#define VCU(f, ...) f(__VA_ARGS__)
#else
/* host: the expected values are the bitwise CRCs */
static uint32_t getCRC8_vcu(uint32_t a, uint16_t *m, int p, uint16_t n) { return crc_bits(a, 8, 0x07, m, n, p); }
static uint32_t getCRC16P1_vcu(uint32_t a, uint16_t *m, int p, uint16_t n) { return crc_bits(a, 16, 0x8005, m, n, p); }
static uint32_t getCRC16P2_vcu(uint32_t a, uint16_t *m, int p, uint16_t n) { return crc_bits(a, 16, 0x1021, m, n, p); }
static uint32_t getCRC32_vcu(uint32_t a, uint16_t *m, int p, uint16_t n) { return crc_bits(a, 32, 0x04C11DB7UL, m, n, p); }
#define VCU(f, ...) f(__VA_ARGS__)
#define CRC_parity_e int
#endif

static uint32_t t_crc8(void)
{
    fill();
    return (uint32_t)VCU(getCRC8_vcu, 0, msg, (CRC_parity_e)0, 128) | ((uint32_t)VCU(getCRC8_vcu, 0x5A, msg, (CRC_parity_e)1, 77) << 16);
}

static uint32_t t_crc16(void)
{
    fill();
    return (uint32_t)VCU(getCRC16P1_vcu, 0, msg, (CRC_parity_e)0, 128) |
           ((uint32_t)VCU(getCRC16P2_vcu, 0xFFFF, msg, (CRC_parity_e)1, 101) << 16);
}

static uint32_t t_crc32(void)
{
    fill();
    return VCU(getCRC32_vcu, 0xFFFFFFFFUL, msg, (CRC_parity_e)0, 128);
}

static uint32_t t_crc32b(void)
{
    fill();
    return VCU(getCRC32_vcu, 0x12345678UL, msg, (CRC_parity_e)1, 55);
}

static uint32_t t_byte(void)
{
    /* __byte() reads and writes: MOVB with *+XARn[AR0] byte offsets */
    static uint16_t tab[256];
    uint32_t h = 0;
    fill();
    for(int i = 0; i < 256; i++) {
        tab[i] = (uint16_t)((i * 7) ^ 0x5A);
    }
    for(int i = 0; i < 128; i++) {
        h = (h * 31) ^ tab[BYTE(msg, i)];
    }
    return h;
}

const test_fn tests[] = { t_crc8, t_crc16, t_crc32, t_crc32b, t_byte };
const char *const test_names[] = { "crc8", "crc16", "crc32", "crc32b", "byte" };
const int test_count = sizeof(tests) / sizeof(tests[0]);
