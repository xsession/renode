/* nrfx logging for bare-metal sample runs: every message is printed on UARTE1 (EasyDMA, polled), one line each,
 * so the Renode runner can check the sample's own log output. */
#ifndef NRFX_LOG_H__
#define NRFX_LOG_H__

void nrfx_sample_log(const char *level, const char *format, ...) __attribute__((format(printf, 2, 3)));
void nrfx_sample_hexdump(const char *level, const void *memory, unsigned length);

#define NRFX_LOG_ERROR(format, ...)   nrfx_sample_log("E", format, ##__VA_ARGS__)
#define NRFX_LOG_WARNING(format, ...) nrfx_sample_log("W", format, ##__VA_ARGS__)
#define NRFX_LOG_INFO(format, ...)    nrfx_sample_log("I", format, ##__VA_ARGS__)
#define NRFX_LOG_DEBUG(format, ...)
#define NRFX_LOG_HEXDUMP_ERROR(p_memory, length)   nrfx_sample_hexdump("E", p_memory, length)
#define NRFX_LOG_HEXDUMP_WARNING(p_memory, length) nrfx_sample_hexdump("W", p_memory, length)
#define NRFX_LOG_HEXDUMP_INFO(p_memory, length)    nrfx_sample_hexdump("I", p_memory, length)
#define NRFX_LOG_HEXDUMP_DEBUG(p_memory, length)
const char *nrfx_sample_error_string(int code);
#define NRFX_LOG_ERROR_STRING_GET(error_code) nrfx_sample_error_string(error_code)

#endif
