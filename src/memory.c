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

/* Nonempty visible strings must be in RAM. The root path may also be an
 * empty ROM literal, tested before hiding the current command bank. */
__noinline int ram_equal(const char *hidden, const char *visible)
{
    int equal;
    if (!*visible) return !ram_byte(hidden);
    __asm { php
            sei }
    POKE(1, 0x34);
    equal = !strcmp(hidden, visible);
    POKE(1, 0x36);
    __asm { plp }
    return equal;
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


/* Descriptors occupy the tail of their allocation, keeping $8000 available as
 * the first program address. The sorted list has no fixed record limit. */
MemoryBlock *memory_blocks, *batch_image, *batch_calls;
unsigned int move_floor;
unsigned char compact_pending;
unsigned char resident_id, resident_last_io, resident_events, resident_tick, resident_delay;

unsigned int memory_start(const MemoryBlock *block)
{
    return (unsigned int)(block + 1) - block->size;
}

void memory_reset(void)
{
    move_floor = MOVE_END;
    compact_pending = 0;
    resident_id = resident_last_io = resident_events = 0;
    memory_blocks = batch_image = batch_calls = (MemoryBlock *)0;
    batch = (char *)0;
}

#pragma code(memory_code)
#pragma data(memory_data)
__noinline MemoryBlock *bank_memory_alloc(unsigned int size, const char *name, unsigned char kind)
{
    MemoryBlock *block, *previous = (MemoryBlock *)0, *next = memory_blocks;
    unsigned int p = WORKSPACE_START, limit, start = 0;
    MemoryBlock *before = (MemoryBlock *)0, *after = (MemoryBlock *)0;
    unsigned char high = kind == MEMORY_BATCH || kind == MEMORY_CONTEXT || kind == MEMORY_RESIDENT;
    if (!size || size > WORKSPACE_SIZE - sizeof(MemoryBlock)) return (MemoryBlock *)0;
    size += sizeof(MemoryBlock);
    for (;;) {
        limit = next ? memory_start(next) : WORKSPACE_END;
        if (limit - p >= size) {
            start = high ? limit - size : p;
            before = previous;
            after = next;
            if (!high) break;
        }
        if (!next) break;
        p = (unsigned int)(next + 1);
        previous = next;
        next = next->next;
    }
    if (!start) return (MemoryBlock *)0;
    block = (MemoryBlock *)(start + size - sizeof(MemoryBlock));
    block->next = after;
    block->size = size;
    block->bytes = size - sizeof(MemoryBlock);
    block->kind = kind;
    block->state = kind == MEMORY_NATIVE ? MEMORY_RUN : MEMORY_WAIT;
    strncpy(block->name, name, 16);
    block->name[16] = 0;
    if (before) before->next = block;
    else memory_blocks = block;
    return block;
}

__noinline void bank_memory_release(MemoryBlock *block)
{
    MemoryBlock **link = &memory_blocks;
    while (*link && *link != block) link = &(*link)->next;
    if (*link) {
        *link = block->next;
        if (move_floor != MOVE_END && (block->kind == MEMORY_BATCH ||
            block->kind == MEMORY_CONTEXT || block->kind == MEMORY_RESIDENT))
            compact_pending = 1;
    }
}

__noinline unsigned int bank_memory_free(void)
{
    MemoryBlock *block;
    unsigned int size = WORKSPACE_SIZE;
    for (block = memory_blocks; block; block = block->next) size -= block->size;
    return size;
}

/* Largest payload, excluding the descriptor required for a new allocation. */
__noinline unsigned int bank_memory_largest(void)
{
    MemoryBlock *block = memory_blocks;
    unsigned int p = WORKSPACE_START, limit, largest = 0;
    for (;;) {
        limit = block ? memory_start(block) : WORKSPACE_END;
        if (limit - p > largest) largest = limit - p;
        if (!block) break;
        p = (unsigned int)(block + 1);
        block = block->next;
    }
    return largest > sizeof(MemoryBlock) ? largest - sizeof(MemoryBlock) : 0;
}

/* Packing upward leaves the descriptor and all handles stable. */
__noinline void bank_memory_shrink(MemoryBlock *block, unsigned int size)
{
    unsigned int start;
    if (!block || !size || size > block->size - sizeof(MemoryBlock)) return;
    start = memory_start(block);
    memmove((char *)block - size, (void *)start, size);
    block->size = size + sizeof(MemoryBlock);
}

__noinline void bank_batch_release(void)
{
    MemoryBlock *block = memory_blocks, *next;
    while (block) {
        next = block->next;
        if (block->kind == MEMORY_BATCH || block->kind == MEMORY_CONTEXT)
            bank_memory_release(block);
        block = next;
    }
    batch_image = batch_calls = (MemoryBlock *)0;
    batch = (char *)0;
}
