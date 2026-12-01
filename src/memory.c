/* Resident access gates never call KERNAL or banked code with ROM hidden. */
#include "core.h"

__noinline void ram_read(void *dst, const void *src, unsigned int size)
{
    __asm { php
            sei }
    POKE(1, 0x34);
    memcpy(dst, src, size);
    POKE(1, 0x36);
    __asm { plp }
}

__noinline void ram_string(char *dst, const char *src)
{
    __asm { php
            sei }
    POKE(1, 0x34);
    strcpy(dst, src);
    POKE(1, 0x36);
    __asm { plp }
}

unsigned char ram_byte(const void *src)
{
    unsigned char value;
    ram_read(&value, src, 1);
    return value;
}

void working_get(unsigned char dev, char *dst)
{
    ram_string(dst, working[location_index(dev)]);
}

void working_set(unsigned char dev, const char *src)
{
    strcpy(working[location_index(dev)], src);
}

void working_clear(unsigned char dev)
{
    working[location_index(dev)][0] = 0;
}

#pragma bss(permanent)
MemoryBlock memory_blocks[MEMORY_SLOTS];
#pragma bss(bss)
static unsigned char batch_slot = MEMORY_NONE;

void memory_reset(void)
{
    memset(memory_blocks, 0, sizeof(memory_blocks));
    batch_slot = MEMORY_NONE;
    batch = (char *)0;
}

/* Examine gaps in address order; records themselves retain stable slot IDs. */
static unsigned int memory_gap(unsigned int size, unsigned char high)
{
    unsigned int p = WORKSPACE_START, next, end, result = 0;
    unsigned char i;
    while (p < WORKSPACE_END) {
        next = WORKSPACE_END;
        end = p;
        for (i = 0; i < MEMORY_SLOTS; ++i) if (memory_blocks[i].size) {
            if (memory_blocks[i].start == p)
                end = p + memory_blocks[i].size;
            else if (memory_blocks[i].start > p && memory_blocks[i].start < next)
                next = memory_blocks[i].start;
        }
        if (end != p) { p = end; continue; }
        if (next - p >= size) {
            if (!high) return p;
            result = next - size;
        }
        p = next;
    }
    return result;
}

unsigned char memory_alloc(unsigned int size, const char *name, unsigned char kind)
{
    unsigned char i;
    unsigned int start;
    if (!size || size > WORKSPACE_SIZE) return MEMORY_NONE;
    for (i = 0; i < MEMORY_SLOTS && memory_blocks[i].size; ++i) {}
    if (i == MEMORY_SLOTS) return MEMORY_NONE;
    start = memory_gap(size, kind == MEMORY_BATCH);
    if (!start) return MEMORY_NONE;
    memory_blocks[i].start = start;
    memory_blocks[i].size = size;
    memory_blocks[i].bytes = size;
    memory_blocks[i].kind = kind;
    memory_blocks[i].state = kind == MEMORY_BATCH ? MEMORY_WAIT : MEMORY_RUN;
    strncpy(memory_blocks[i].name, name, 16);
    memory_blocks[i].name[16] = 0;
    return i;
}

void memory_release(unsigned char slot)
{
    if (slot < MEMORY_SLOTS) memory_blocks[slot].size = 0;
}

unsigned int memory_free(void)
{
    unsigned int size = WORKSPACE_SIZE;
    unsigned char i;
    for (i = 0; i < MEMORY_SLOTS; ++i) size -= memory_blocks[i].size;
    return size;
}

unsigned int memory_largest(void)
{
    unsigned int low = 0, high = WORKSPACE_SIZE, mid;
    while (low < high) {
        mid = low + (high - low + 1) / 2;
        if (memory_gap(mid, 0)) low = mid;
        else high = mid - 1;
    }
    return low;
}

/* Batch loading reserves a whole gap, then packs the actual image at its top.
 * This keeps the fixed program start available for a future native loader. */
void memory_shrink(unsigned char slot, unsigned int size)
{
    MemoryBlock *block;
    unsigned int start;
    if (slot >= MEMORY_SLOTS) return;
    block = memory_blocks + slot;
    if (!size || size > block->size) return;
    start = block->start + block->size - size;
    memmove((void *)start, (void *)block->start, size);
    block->start = start;
    block->size = size;
}

void batch_release(void)
{
    memory_release(batch_slot);
    batch_slot = MEMORY_NONE;
    batch = (char *)0;
}

unsigned char batch_allocate(unsigned int size, const char *name)
{
    batch_slot = memory_alloc(size, name, MEMORY_BATCH);
    if (batch_slot == MEMORY_NONE) return 0;
    batch = (char *)memory_blocks[batch_slot].start;
    return 1;
}

void batch_commit(unsigned int size)
{
    memory_shrink(batch_slot, size + 1);
    memory_blocks[batch_slot].bytes = size;
    batch = (char *)memory_blocks[batch_slot].start;
}
