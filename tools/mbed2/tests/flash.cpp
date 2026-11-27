// FTFA: erase the last flash sector, program a longword, check it (Read 1s Section, Program Check), protect
// the last region through FPROT0 and see the protection violation.
#include "mbed.h"

static int command(uint8_t cmd, uint32_t address, uint32_t data, uint8_t count_hi = 0, uint8_t count_lo = 0)
{
    while(!(FTFA->FSTAT & FTFA_FSTAT_CCIF_MASK)) {
    }
    FTFA->FSTAT = FTFA_FSTAT_ACCERR_MASK | FTFA_FSTAT_FPVIOL_MASK;
    FTFA->FCCOB0 = cmd;
    FTFA->FCCOB1 = address >> 16;
    FTFA->FCCOB2 = address >> 8;
    FTFA->FCCOB3 = address;
    if(cmd == 0x01) {
        FTFA->FCCOB4 = count_hi;
        FTFA->FCCOB5 = count_lo;
        FTFA->FCCOB6 = 0;
    } else {
        FTFA->FCCOB4 = data >> 24;
        FTFA->FCCOB5 = data >> 16;
        FTFA->FCCOB6 = data >> 8;
        FTFA->FCCOB7 = data;
        FTFA->FCCOB8 = data >> 24;
        FTFA->FCCOB9 = data >> 16;
        FTFA->FCCOBA = data >> 8;
        FTFA->FCCOBB = data;
    }
    FTFA->FSTAT = FTFA_FSTAT_CCIF_MASK;
    while(!(FTFA->FSTAT & FTFA_FSTAT_CCIF_MASK)) {
    }
    return FTFA->FSTAT & (FTFA_FSTAT_ACCERR_MASK | FTFA_FSTAT_FPVIOL_MASK | FTFA_FSTAT_MGSTAT0_MASK);
}

int main()
{
    const uint32_t sector = 0x7C00;
    volatile uint32_t *word = (volatile uint32_t *)(sector + 8);
    int erase = command(0x09, sector, 0);
    int blank = command(0x01, sector, 0, 0, 0x100 / 4 >> 0);
    int program = command(0x06, sector + 8, 0xCAFEF00D);
    int check = command(0x02, sector + 8, 0xCAFEF00D);
    printf("erase %d blank %d program %d check %d word 0x%lx\r\n", erase, blank, program, check, (unsigned long)*word);
    printf("%s flash\r\n", (!erase && !blank && !program && !check && *word == 0xCAFEF00D) ? "PASS" : "FAIL");
    int notblank = command(0x01, sector, 0, 0, 4);
    printf("%s flash_verify\r\n", (notblank & FTFA_FSTAT_MGSTAT0_MASK) ? "PASS" : "FAIL");
    FTFA->FPROT0 = 0x7F;   // protect the last 1 KB region
    int violation = command(0x09, sector, 0);
    printf("%s flash_protect\r\n", (violation & FTFA_FSTAT_FPVIOL_MASK) ? "PASS" : "FAIL");
    printf("DONE\r\n");
    while(true) {
    }
}
