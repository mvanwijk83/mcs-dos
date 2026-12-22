/* CPU RAM available to the shell; screen/font storage lives above this. */
#ifndef MCS_MEMORY_H
#define MCS_MEMORY_H

#define SHELL_RAM_END 53248U
#define SHELL_STACK_SIZE 2048U
#define WORKSPACE_START 0x8000U
#define WORKSPACE_END 0xa000U
#define WORKSPACE_SIZE (WORKSPACE_END - WORKSPACE_START)
#define MEMORY_BATCH 1
#define MEMORY_NATIVE 2
#define MEMORY_TEMP 3
#define MEMORY_RUN 1
#define MEMORY_WAIT 2
#define MEMORY_CONTEXT 4
#define MEMORY_RESIDENT 5
#define TSR_PROMPT 2
#define TSR_TIMER 4
#define TSR_IDLE 8
#define TSR_KEY 16
#define TSR_FILEIO 64
/* KEEP bit 7 becomes bit 0 after INIT, leaving bit 7 for queued I/O. */
#define TSR_INVOKE 128
#define TSR_LISTENER 1
#define TSR_PENDING 128
#define TSR_PERIODIC (TSR_TIMER | TSR_IDLE)
extern unsigned char resident_id, resident_last_io, resident_events, resident_tick, resident_delay;
void resident_service(unsigned char operation);
#define HIDDEN_STATE_SIZE 4415U
#define MOVE_END 0xc000U
extern unsigned int move_floor;
extern unsigned char compact_pending;
__noinline unsigned char resident_move(unsigned int address, unsigned char id);
typedef struct MemoryBlock {
    struct MemoryBlock *next;
    unsigned int size, bytes;
    char name[17];
    unsigned char kind, state;
} MemoryBlock;
extern MemoryBlock *memory_blocks;
extern MemoryBlock *batch_image, *batch_calls;
void memory_reset(void);
MemoryBlock *memory_alloc(unsigned int size, const char *name, unsigned char kind);
void memory_release(MemoryBlock *block);
unsigned int memory_start(const MemoryBlock *block);
/* A native image must start at $8000 and leave room for its descriptor.
 * Higher gaps are available to general allocations only. */
static __forceinline unsigned int memory_program_capacity(void)
{
    unsigned int limit = memory_blocks ? memory_start(memory_blocks) : WORKSPACE_END;
    return limit > WORKSPACE_START + sizeof(MemoryBlock) ?
        limit - WORKSPACE_START - sizeof(MemoryBlock) : 0;
}
unsigned int memory_free(void);
unsigned int memory_largest(void);
void memory_shrink(MemoryBlock *block, unsigned int size);
void batch_release(void);
void ram_read(void *dst, const void *src, unsigned int size);
void ram_string(char *dst, const char *src);
int ram_equal(const char *hidden, const char *visible);
unsigned char ram_byte(const void *src);
void working_get(unsigned char dev, char *dst);
void working_set(unsigned char dev, const char *src);
void working_clear(unsigned char dev);

#ifdef MCS_DEFINE_LAYOUT
#include "cart-protocol.h"
#pragma section(startup, 0)
#pragma region(startup, 0x0801, 0x0880, , , {startup})
/* The bridge copy is at most 255 bytes from $0880; reserve its unused tail
 * explicitly for the directory lock bitmap and small formatting buffers. */
#pragma section(dir_cache, 0, , , bss)
#pragma region(dir_cache, 0x0980, 0x09c0, , , {dir_cache})
/* Keep the mapping routines next to the public gate, outside general RAM. */
#pragma section(bank_switch, 0)
#pragma region(bank_switch, 0x09c0, 0x09fc, , , {bank_switch})
#pragma section(native_api, 0)
#pragma region(native_api, 0x09fc, 0x0a00, , , {native_api})
#pragma data(native_api)
/* JSR $09FC jumps through the active native entry frame at workspace+144. */
__export const unsigned char native_api_stub[] = {0x6c, 0x90, 0xc3};
#pragma data(data)
/* Only named command banks are consumed from the compiler's CRT output. Its
 * automatic bank-zero boot image otherwise compresses the whole resident shell
 * into one bank. Give that unused image a one-byte main region; the real loader
 * consumes the separately linked PRG. $097F is beyond the 255-byte bridge. */
#pragma section(crt_stub, 0)
#pragma region(main, 0x097f, 0x0980, , , {crt_stub})
#pragma data(crt_stub)
__export const unsigned char cartridge_link_stub = 0;
#pragma data(data)
#pragma region(resident, 0x0a00, 0x8000, , , {code, data, bss, heap})
#pragma section(command_scratch, 0, , , bss)
#pragma region(command_scratch, 0xc300, 0xc6c0, , , {command_scratch})
#pragma section(flash_cache, 0, , , bss)
#pragma region(flash_cache, CART_CACHE_ADDRESS, CART_CACHE_ADDRESS + CART_CACHE_SIZE, , , {flash_cache})
#pragma section(hidden_state, 0, , , bss)
#pragma region(hidden_state, 0xa000, 0xb13f, , , {hidden_state})
/* The shell writes through KERNAL ROM and maps it out only for history reads. */
#pragma section(history_ram, 0, , , bss)
#pragma region(history, 0xf800, 0xfda0, , , {history_ram})
/* Raw readers build a chunk below KERNAL, then copy it through ram_read. */
#pragma section(raw_scratch, 0, , , bss)
#pragma region(raw_scratch, 0xe440, 0xe540, , , {raw_scratch})
#pragma region(shellstack, 0xc800, 0xd000, , , {stack})
#pragma stacksize(SHELL_STACK_SIZE)
#pragma heapsize(0)
#endif
extern void BSSEnd;

#endif
