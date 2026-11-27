/* The table that TI's ARM linker builds for crc_table(NAME, algorithm=...) in a linker command file
 * (layout per the TI ARM Assembly Language Tools user's guide, "Linker-Generated CRC Tables"). Under GNU Arm
 * the examples builder (tools/concerto/examples/build_example.py) generates the table after linking. */
#ifndef CRC_TBL_H
#define CRC_TBL_H
#include <stdint.h>

#define CRC32_PRIME     0   /* 0x04C11DB7, initial value 0, no reflection, no final XOR */
#define CRC16_802_15_4  1   /* 0x1021 */
#define CRC16_ALT       2   /* 0x8005 */
#define CRC8_PRIME      3   /* 0x07 */

typedef struct crc_record
{
    uint64_t crc_value;
    uint32_t crc_alg_ID;
    uint32_t addr;          /* start address */
    uint32_t size;          /* bytes */
    uint32_t padding;
} CRC_RECORD;

typedef struct crc_table
{
    uint32_t rec_size;
    uint32_t num_recs;
    CRC_RECORD recs[1];
} CRC_TABLE;
#endif
