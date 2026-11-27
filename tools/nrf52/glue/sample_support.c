/* Support code for bare-metal nrfx sample runs: log output on UARTE1 and the assert hook. */
#include <stdarg.h>
#include <stdio.h>
#include <string.h>
#include <nrf.h>

static char line[256];

#ifndef LOG_UARTE
#define LOG_UARTE NRF_UARTE1
#endif

static void uarte1_write(const char *data, unsigned length)
{
    static char dma[256];
    if (length > sizeof(dma)) { length = sizeof(dma); }
    memcpy(dma, data, length);
    LOG_UARTE->PSEL.TXD = 6;
    LOG_UARTE->BAUDRATE = UARTE_BAUDRATE_BAUDRATE_Baud115200;
    LOG_UARTE->ENABLE = UARTE_ENABLE_ENABLE_Enabled;
    LOG_UARTE->EVENTS_ENDTX = 0;
    LOG_UARTE->TXD.PTR = (uint32_t)dma;
    LOG_UARTE->TXD.MAXCNT = length;
    LOG_UARTE->TASKS_STARTTX = 1;
    while (!LOG_UARTE->EVENTS_ENDTX) { }
    LOG_UARTE->EVENTS_ENDTX = 0;
}

void nrfx_sample_log(const char *level, const char *format, ...)
{
    uint32_t primask = __get_PRIMASK();
    __disable_irq();
    int n = snprintf(line, sizeof(line), "%s: ", level);
    va_list ap;
    va_start(ap, format);
    n += vsnprintf(line + n, sizeof(line) - n - 2, format, ap);
    va_end(ap);
    if (n > (int)sizeof(line) - 2) { n = sizeof(line) - 2; }
    line[n++] = '\r';
    line[n++] = '\n';
    uarte1_write(line, n);
    __set_PRIMASK(primask);
}

void nrfx_sample_hexdump(const char *level, const void *memory, unsigned length)
{
    const unsigned char *p = memory;
    char buf[3 * 16 + 1];
    for (unsigned i = 0; i < length; i += 16) {
        unsigned k = 0;
        for (unsigned j = i; j < length && j < i + 16; j++) {
            k += snprintf(buf + k, sizeof(buf) - k, "%02x ", p[j]);
        }
        nrfx_sample_log(level, "%s", buf);
    }
}

void nrfx_sample_assert(const char *file, int line_number)
{
    nrfx_sample_log("E", "ASSERT %s:%d", file, line_number);
    for (;;) { }
}

#include <nrfx.h>

const char *nrfx_sample_error_string(int code)
{
    switch (code) {
    case NRFX_SUCCESS: return "NRFX_SUCCESS";
    case NRFX_ERROR_INTERNAL: return "NRFX_ERROR_INTERNAL";
    case NRFX_ERROR_NO_MEM: return "NRFX_ERROR_NO_MEM";
    case NRFX_ERROR_NOT_SUPPORTED: return "NRFX_ERROR_NOT_SUPPORTED";
    case NRFX_ERROR_INVALID_PARAM: return "NRFX_ERROR_INVALID_PARAM";
    case NRFX_ERROR_INVALID_STATE: return "NRFX_ERROR_INVALID_STATE";
    case NRFX_ERROR_INVALID_LENGTH: return "NRFX_ERROR_INVALID_LENGTH";
    case NRFX_ERROR_TIMEOUT: return "NRFX_ERROR_TIMEOUT";
    case NRFX_ERROR_FORBIDDEN: return "NRFX_ERROR_FORBIDDEN";
    case NRFX_ERROR_NULL: return "NRFX_ERROR_NULL";
    case NRFX_ERROR_INVALID_ADDR: return "NRFX_ERROR_INVALID_ADDR";
    case NRFX_ERROR_BUSY: return "NRFX_ERROR_BUSY";
    case NRFX_ERROR_ALREADY: return "NRFX_ERROR_ALREADY";
    case NRFX_ERROR_DRV_TWI_ERR_OVERRUN: return "NRFX_ERROR_DRV_TWI_ERR_OVERRUN";
    case NRFX_ERROR_DRV_TWI_ERR_ANACK: return "NRFX_ERROR_DRV_TWI_ERR_ANACK";
    case NRFX_ERROR_DRV_TWI_ERR_DNACK: return "NRFX_ERROR_DRV_TWI_ERR_DNACK";
    default: return "unknown";
    }
}

/* newlib stubs */
int _close(int f) { (void)f; return -1; }
int _lseek(int f, int o, int w) { (void)f; (void)o; (void)w; return 0; }
int _read(int f, char *b, int l) { (void)f; (void)b; (void)l; return 0; }
int _write(int f, char *b, int l) { (void)f; uarte1_write(b, l); return l; }
int _fstat(int f, void *s) { (void)f; (void)s; return 0; }
int _isatty(int f) { (void)f; return 1; }
void *_sbrk(int increment)
{
    extern char end;
    static char *heap = &end;
    char *previous = heap;
    heap += increment;
    return previous;
}
