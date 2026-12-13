/* Batch invocations share immutable source images. Only suspended, live parser
 * state is copied into the arena; neither C stack nor a fixed table limits CALL. */
#include "core.h"
#pragma code(call_code)
#pragma data(call_data)

static BatchImage *image_data(MemoryBlock *block)
{
    return (BatchImage *)memory_start(block);
}

static char *image_text(MemoryBlock *block)
{
    BatchImage *image = image_data(block);
    return (char *)(image + 1) + image->dirlength;
}

static int evict_idle(unsigned char disks)
{
    MemoryBlock *block = memory_blocks, *next;
    int found = 0;
    while (block) {
        next = block->next;
        if (block->kind == MEMORY_BATCH && !image_data(block)->refs &&
            (!disks || image_data(block)->dev)) {
            memory_release(block);
            found = 1;
        }
        block = next;
    }
    return found;
}

__noinline void bank_batch_cache_clear(void)
{
    evict_idle(0);
}

static MemoryBlock *find_image(void)
{
    MemoryBlock *block;
    BatchImage *image;
    /* Removable media can change without a DOS status or a different disk ID.
     * Reopen idle disk scripts; live CALL/recursive images remain snapshots. */
    if (p1.dev) evict_idle(1);
    for (block = memory_blocks; block; block = block->next) {
        if (block->kind != MEMORY_BATCH) continue;
        image = image_data(block);
        /* Path has resolved aliases and typed case. Raw native filename bytes
         * can still identify distinct files, even when they display alike. */
        if (image->dev == p1.dev && !strcmp(block->name, p1.name) &&
            !strcmp((char *)(image + 1), p1.dir)) return block;
    }
    return (MemoryBlock *)0;
}

/* A whole-gap reservation permits exact byte limits on devices that only
 * report block counts. Retry after evicting idle images if the source won't fit. */
static MemoryBlock *load_image(unsigned char type)
{
    MemoryBlock *block;
    BatchImage *image;
    unsigned int capacity, prefix, length;
    int n, extra;
    prefix = sizeof(BatchImage) + strlen(p1.dir) + 1;
    for (;;) {
        capacity = memory_largest();
        if (capacity <= prefix) {
            if (evict_idle(0)) continue;
            error(SYSOUT_OUT_OF_MEMORY);
            return (MemoryBlock *)0;
        }
        block = memory_alloc(capacity, p1.name, MEMORY_BATCH);
        if (!block) {
            error(SYSOUT_OUT_OF_MEMORY);
            return (MemoryBlock *)0;
        }
        image = image_data(block);
        image->refs = 1; /* Pin the incomplete allocation. */
        image->dev = p1.dev;
        image->dirlength = prefix - sizeof(BatchImage);
        strcpy((char *)(image + 1), p1.dir);
        /* A command search already resolved the exact entry. Avoid rereading
         * a whole disk directory just to recover the type from a partial list. */
        if (!(type ? openreadtype(&p1, 2, type) : openread(&p1, 2))) {
            memory_release(block);
            return (MemoryBlock *)0;
        }
        length = capacity - prefix - 1;
        n = readio(2, (char *)image + prefix, length);
        extra = n == length ? readio(2, io, 1) : 0;
        channel_close(2);
        if (n < 0 || extra) {
            memory_release(block);
            if (n >= 0 && extra > 0 && evict_idle(0)) continue;
            error(n < 0 || extra < 0 ? SYS_BATCH_TOO_LARGE_OR_UNREADABLE : SYSOUT_OUT_OF_MEMORY);
            return (MemoryBlock *)0;
        }
        ((char *)image)[prefix + n] = 0;
        memory_shrink(block, prefix + n + 1);
        block->bytes = n;
        image_data(block)->refs = 0;
        return block;
    }
}

static void activate(MemoryBlock *block)
{
    batch_image = block;
    ++image_data(block)->refs;
    batch = image_text(block);
    batchlen = block->bytes;
    batchpos = 0;
    batch_reset();
    batching = 1;
}

__noinline int bank_runbatch(unsigned char type)
{
    MemoryBlock *block;
    if (!batching) batch_release();
    block = find_image();
    if (!block) block = load_image(type);
    /* Load before retiring the current invocation, so a failed chain leaves
     * its parameters, blocks and loops intact. Older CALL continuations stay. */
    if (!block) return 0;
    if (batching) --image_data(batch_image)->refs;
    batchstop = 0;
    activate(block);
    return 1;
}

/* Completed statement frames need no snapshot. FOR frames must retain their
 * body even when positioned at its end, since another iteration may follow. */
static MemoryBlock *save_caller(void)
{
    MemoryBlock *block;
    BatchSaved *saved;
    unsigned char depth = batchdepth, arglength = 0, argbase = LINE - 1, i, loop;
    unsigned int p, n, textlength, rawlength, size;
    char *dst;
    while (depth && !batchframes[depth - 1].loop) {
        p = batchframes[depth - 1].pos;
        n = batchframes[depth - 1].end;
        while (p < n && (batchtext[p] == ' ' || batchtext[p] == 9 ||
                        batchtext[p] == 13 || batchtext[p] == 10)) ++p;
        if (p != n) break;
        --depth;
    }
    for (i = 0; i < 10; ++i) if (batchparam[i] != LINE - 1) {
        if (batchparam[i] < argbase) argbase = batchparam[i];
        n = batchparam[i] + strlen(batchargs + batchparam[i]) + 1;
        if (n > arglength) arglength = n;
    }
    if (arglength) arglength -= argbase;
    textlength = depth ? strlen(batchtext) + 1 : 0;
    rawlength = (textlength + 6) / 8;
    loop = batchloops[0].active != 0;
    size = sizeof(BatchSaved) + arglength + textlength + rawlength +
        depth * sizeof(BatchFrame) + (loop ? sizeof(BatchLoop) : 0);
    block = memory_alloc(size, SYSOUT_CALL_STATE, MEMORY_CONTEXT);
    if (!block && evict_idle(0)) block = memory_alloc(size, SYSOUT_CALL_STATE, MEMORY_CONTEXT);
    if (!block) { error(SYSOUT_OUT_OF_MEMORY); return (MemoryBlock *)0; }
    saved = (BatchSaved *)memory_start(block);
    saved->previous = batch_calls;
    saved->image = batch_image;
    saved->pos = batchpos;
    saved->textlength = textlength;
    saved->arglength = arglength;
    saved->depth = depth;
    saved->loop = loop;
    saved->echo = echoon;
    for (i = 0; i < 10; ++i)
        saved->param[i] = batchparam[i] == LINE - 1 ? LINE - 1 : batchparam[i] - argbase;
    dst = (char *)(saved + 1);
    memcpy(dst, batchargs + argbase, arglength); dst += arglength;
    memcpy(dst, batchtext, textlength); dst += textlength;
    memcpy(dst, batchraw, rawlength); dst += rawlength;
    memcpy(dst, batchframes, depth * sizeof(BatchFrame)); dst += depth * sizeof(BatchFrame);
    if (loop) memcpy(dst, batchloops, sizeof(BatchLoop));
    return block;
}

__noinline void bank_callcmd(void)
{
    MemoryBlock *image, *saved;
    unsigned char n;
    if (!batching) return;
    if (argc < 2) { error(SYSOUT_INVALID_PARAM); return; }
    if (!path(args[1], &p1)) return;
    n = strlen(p1.name);
    if (!strchr(p1.name, '.') && n && n <= 12) {
        /* Path has already converted typed text to native filename bytes. */
        filename(".BAT", p1.name + n);
        n += 4;
    }
    if (strlen(p1.dir) + n + (p1.dir[0] && n) + 1 >= PATHSIZE) {
        error(SYSOUT_PATH_TOO_LONG);
        return;
    }
    if (n < 4 || stricmp(p1.name + n - 4, ".BAT") ||
        strchr(p1.name, '*') || strchr(p1.name, '?')) {
        error(SYSOUT_INVALID_PARAM);
        return;
    }
    image = find_image();
    /* A cached target must survive reclamation while saving its caller. */
    if (image) ++image_data(image)->refs;
    saved = save_caller();
    if (!saved) {
        if (image) --image_data(image)->refs;
        return;
    }
    if (image) --image_data(image)->refs;
    else image = load_image(0);
    if (!image) { memory_release(saved); return; }
    batch_calls = saved;
    activate(image);
    batch_parameters(0);
}

__noinline int bank_batch_return(void)
{
    MemoryBlock *block = batch_calls;
    BatchSaved *saved;
    unsigned int rawlength;
    char *src;
    if (!block) return 0;
    saved = (BatchSaved *)memory_start(block);
    --image_data(batch_image)->refs;
    batch_calls = saved->previous;
    batch_image = saved->image;
    batch = image_text(batch_image);
    batchlen = batch_image->bytes;
    batchpos = saved->pos;
    batchdepth = saved->depth;
    echoon = saved->echo;
    memcpy(batchparam, saved->param, sizeof(batchparam));
    memset(batchargs, 0, sizeof(batchargs));
    memset(batchloops, 0, sizeof(batchloops));
    src = (char *)(saved + 1);
    memcpy(batchargs, src, saved->arglength); src += saved->arglength;
    memcpy(batchtext, src, saved->textlength); src += saved->textlength;
    rawlength = (saved->textlength + 6) / 8;
    memcpy(batchraw, src, rawlength); src += rawlength;
    memcpy(batchframes, src, batchdepth * sizeof(BatchFrame)); src += batchdepth * sizeof(BatchFrame);
    if (saved->loop) memcpy(batchloops, src, sizeof(BatchLoop));
    memory_release(block);
    batching = 1;
    return 1;
}
