/* RL78 core tests: each test returns an 8-bit checksum of what it computed (main's value goes to A at HALT). */
#include <stdint.h>
static inline uint32_t mix(uint32_t h, uint32_t v) { h ^= v; h *= 16777619u; return h; }
static inline int fold(uint32_t h) { return (int)((h ^ (h >> 8) ^ (h >> 16) ^ (h >> 24)) & 0xFF); }
