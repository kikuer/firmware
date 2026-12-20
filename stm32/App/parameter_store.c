#include "parameter_store.h"

#define MAGIC 0x31524150u
#define COMMITTED 0x5041524du
#define EMPTY 0xffffffffu
#define RECORD_SIZE 16u

static uint32_t crc32_word(uint32_t crc, uint32_t word)
{
    for (unsigned n = 0; n < 4u; ++n) {
        crc ^= (word >> (8u * n)) & 0xffu;
        for (unsigned b = 0; b < 8u; ++b) crc = (crc >> 1) ^ (0xedb88320u & (0u - (crc & 1u)));
    }
    return crc;
}
static uint32_t record_crc(uint32_t data) { return crc32_word(crc32_word(0xffffffffu, MAGIC), data) ^ 0xffffffffu; }
int parameters_valid(parameters_t p)
{ return p.temperature_tenths >= 100u && p.temperature_tenths <= 800u && p.timeout_seconds >= 3u && p.timeout_seconds <= 30u; }

static int read_record(const parameter_storage_t *s, uint32_t address, uint32_t r[4])
{
    for (unsigned i = 0; i < 4u; ++i) if (!s->read_word(address + i * 4u, &r[i])) return 0;
    return 1;
}
int parameters_load(const parameter_storage_t *s, parameters_t *out)
{
    int found = 0;
    *out = (parameters_t){PARAMETER_DEFAULT_TEMP_TENTHS, PARAMETER_DEFAULT_TIMEOUT_SECONDS};
    for (uint32_t off = 0; off < PARAMETER_FLASH_SIZE; off += RECORD_SIZE) {
        uint32_t r[4];
        if (!read_record(s, PARAMETER_FLASH_BASE + off, r)) return -1;
        parameters_t p = {(uint16_t)r[1], (uint16_t)(r[1] >> 16)};
        if (r[0] == MAGIC && r[2] == record_crc(r[1]) && r[3] == COMMITTED && parameters_valid(p)) {
            *out = p; found = 1;
        }
    }
    return found;
}
int parameters_save(const parameter_storage_t *s, parameters_t p)
{
    uint32_t next = 0, r[4], verify;
    if (!parameters_valid(p)) return 0;
    /* Append after every used or torn slot; never reprogram a partly written slot. */
    for (uint32_t off = 0; off < PARAMETER_FLASH_SIZE; off += RECORD_SIZE) {
        if (!read_record(s, PARAMETER_FLASH_BASE + off, r)) return 0;
        if (r[0] != EMPTY || r[1] != EMPTY || r[2] != EMPTY || r[3] != EMPTY) next = off + RECORD_SIZE;
    }
    if (next >= PARAMETER_FLASH_SIZE) return 0;
    uint32_t data = (uint32_t)p.temperature_tenths | ((uint32_t)p.timeout_seconds << 16);
    const uint32_t words[4] = {MAGIC, data, record_crc(data), COMMITTED};
    for (unsigned i = 0; i < 4u; ++i) {
        uint32_t address = PARAMETER_FLASH_BASE + next + i * 4u;
        if (!s->write_word(address, words[i]) || !s->read_word(address, &verify) || verify != words[i]) return 0;
    }
    return 1;
}
