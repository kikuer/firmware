#ifndef UPDATE_CORE_H
#define UPDATE_CORE_H
#include <stddef.h>
#include <stdint.h>

/* STM32F407ZG, 1 MiB. Erase boundaries are hardware sector boundaries. */
#define UPDATE_APP_BASE   0x08020000u
#define UPDATE_STAGE_BASE 0x08080000u
#define UPDATE_META_BASE  0x080e0000u
#define UPDATE_SLOT_SIZE  0x00060000u
#define UPDATE_META_SIZE  0x00020000u
#define UPDATE_PENDING    0xfffffffeu
#define UPDATE_INSTALLED  0xfffffffcu
#define UPDATE_ERASED     0xffffffffu

typedef struct { uint32_t size, crc, state; } update_record_t;
typedef struct {
    int (*read)(uint32_t address, void *data, size_t size);
    int (*write_word)(uint32_t address, uint32_t word);
    int (*erase_stage)(void);
    int (*erase_app)(void);
} update_storage_t;

typedef struct {
    update_storage_t storage;
    uint32_t size, crc, offset;
    int receiving;
} update_session_t;

uint32_t update_crc32(uint32_t crc, const void *data, size_t size);
int update_vector_valid(uint32_t stack, uint32_t reset, uint32_t size);
/* 0 = no committed image, 1 = installed, 2 = pending, -1 = storage error. */
int update_latest(const update_storage_t *storage, update_record_t *record, uint32_t *address);
int update_begin(update_session_t *session, uint32_t size, uint32_t crc);
int update_data(update_session_t *session, uint32_t offset, uint32_t word);
int update_finish(update_session_t *session);
/* Returns 1 only when there is a validated installed image, otherwise 0. */
int update_recover(const update_storage_t *storage);
enum { UPDATE_WAIT = 0, UPDATE_RESET = 1, UPDATE_BOOT_APP = 2 };
int update_idle_action(int install_ready, int valid_app, uint32_t idle_ms);
#endif
