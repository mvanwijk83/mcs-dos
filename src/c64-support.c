/* Direct screen output, disk channels, directory parsing and bounded text
 * formatting. These routines preserve the shell's C64-specific behavior. */
#include "c64-support.h"
#include <string.h>
#include <ctype.h>
#include "cart.h"

typedef const char *StringPtr;
static unsigned char reverse_mask;

/* Only host directory channels opt in. Buffers belong to an open stream and
 * are discarded on close/reopen; no directory entries survive a command. */
typedef struct ChannelReadBuffer {
    unsigned char data[128], position, used, active, ended;
} ChannelReadBuffer;
static ChannelReadBuffer readbuffers[2];

void channel_buffer(char f, unsigned char active)
{
    ChannelReadBuffer *b;
    if (f != 4 && f != 6) return;
    b = &readbuffers[f == 6];
    b->active = active;
    b->position = b->used = b->ended = 0;
}

/* Find the first character belonging to a set; return its address, or null if absent.
 *
 * s: String to search.
 * accept: Terminated set of accepted characters. */
char *strpbrk(const char *s, const char *accept)
{
    while (*s) {
        if (strchr(accept, *s))
            return (char *)s;
        ++s;
    }
    return 0;
}

/* Compare two terminated strings without case sensitivity; return their ordering.
 *
 * a: First string.
 * b: Second string. */
int stricmp(const char *a, const char *b)
{
    /* Fold each byte once; this form also works in aggressively inlined builds. */
    unsigned char x, y;
    do {
        x = toupper(*a++);
        y = toupper(*b++);
        if (x != y)
            return (int)x - (int)y;
    } while (x);
    return 0;
}

/* Compare at most n characters without case sensitivity; return their ordering.
 *
 * a: First string.
 * b: Second string.
 * n: Maximum characters to compare. */
int strnicmp(const char *a, const char *b, unsigned int n)
{
    unsigned char x, y;
    while (n--) {
        x = toupper(*a++);
        y = toupper(*b++);
        if (x != y)
            return (int)x - (int)y;
        if (!x)
            break;
    }
    return 0;
}

/* Set the reverse-video mask used by direct screen output.
 *
 * r: Nonzero enables reverse video; zero disables it. */
void screen_reverse(unsigned char r)
{
    reverse_mask = r ? 128 : 0;
}

/* Convert PETSCII to a screen code and write at the hardware text cursor.
 *
 * c: Character to display; control codes are not executed. */
void screen_putc(unsigned char c)
{
    /* Write screen RAM directly: no KERNAL control codes or scrolling. */
    /* Each 32-character PETSCII range maps to a screen-code range. */
    static const unsigned char screen_codes[8] = {128, 32, 0, 64, 192, 96, 64, 96};
    static unsigned char row_y = 255;
    static unsigned int row_offset;
    unsigned char x = wherex(), y = wherey();
    unsigned int p;
    if (y != row_y) {
        row_y = y;
        row_offset = 40U * y;
    }
    p = row_offset + x;
    c = screen_codes[c >> 5] + (c & 31);
    POKE((unsigned int)PEEK(648) * 256 + p, c | reverse_mask);
    POKE(0xd800 + p, PEEK(646));
    if (++x == 40) {
        x = 0;
        if (y < 24)
            ++y;
        gotoxy(x, y);
    } else {
        /* Same row: its KERNAL line pointers remain valid. Avoid PLOT for
         * every glyph; update the cursor column directly. */
        POKE(0x00d3, x);
    }
}

/* Display a terminated string directly in screen RAM.
 *
 * s: PETSCII text to display. */
void screen_puts(const char *s)
{
    while (*s)
        screen_putc(*s++);
}

/* Write spaces starting at the hardware text cursor.
 *
 * n: Number of screen cells to clear. */
void screen_clear(unsigned char n)
{
    while (n--)
        screen_putc(' ');
}

/* Route a logical file to cartridge storage or KERNAL; return zero on success.
 *
 * f: Logical file number.
 * d: Device (0=cartridge).
 * s: Secondary address.
 * n: Terminated native open request. */
unsigned char channel_open(char f, char d, char s, const char *n)
{
    channel_buffer(f, 0);
    if (!d)
        return cart_open(f, s, n);
    if (f >= 0 && f < CART_CHANNEL_COUNT)
        cart_channels[f] = 0;
    krnio_setnam(n);
    return krnio_open(f, d, s) ? 0 : 1;
}

/* Read from the owner of a channel, resetting KERNAL read status for disk access.
 *
 * f: Open logical file.
 * p: Destination buffer.
 * n: Maximum byte count; return bytes read or a negative error. */
int channel_read(char f, void *p, unsigned int n)
{
    ChannelReadBuffer *b;
    unsigned char *out = p;
    unsigned int copied = 0;
    int got;
    if (f >= 0 && f < CART_CHANNEL_COUNT && cart_channels[f])
        return cart_read(f, p, n);
    if ((f == 4 || f == 6) && readbuffers[f == 6].active) {
        b = &readbuffers[f == 6];
        while (copied < n) {
            if (b->position == b->used) {
                if (b->ended) return copied;
                krnio_pstatus[f] = KRNIO_OK;
                got = krnio_read(f, (char *)b->data, sizeof(b->data));
                if (got < 0) return copied ? copied : -1;
                b->position = 0; b->used = got;
                b->ended = krnio_pstatus[f] == KRNIO_EOF;
                if (!got) return copied;
            }
            out[copied++] = b->data[b->position++];
        }
        return copied;
    }
    /* The shell owns EOF state and resets it after a U1 block command. */
    krnio_pstatus[f] = KRNIO_OK;
    return krnio_read(f, (char *)p, n);
}

/* Write to the owner of a channel; disk writes stop on the first KERNAL error.
 *
 * f: Open logical file.
 * p: Source buffer.
 * n: Requested byte count; return bytes written or a negative error. */
int channel_write(char f, const void *p, unsigned int n)
{
    if (f >= 0 && f < CART_CHANNEL_COUNT && cart_channels[f])
        return cart_write(f, p, n);
    unsigned int i = 0;
    const char *s = p;
    if (!krnio_chkout(f))
        return -1;
    /* CHROUT returns the character in A, not a success flag: zero is data. */
    while (i < n) {
        krnio_chrout(s[i]);
        if (krnio_status())
            break;
        ++i;
    }
    krnio_clrchn();
    return i;
}

/* Open directory enumeration and skip the disk directory load address.
 *
 * f: Logical file number.
 * d: Device; return zero on success. */
#pragma code(volume_code)
#pragma data(volume_data)
__noinline unsigned char bank_directory_open(char f, char d)
{
    char address[2];
    if (!d)
        return cart_directory(f, 1, 0);
    if (channel_open(f, d, 0, "$"))
        return 1;
    return channel_read(f, address, 2) != 2;
}

/* Decode one BASIC directory line into a bounded entry.
 *
 * f: Open directory logical file.
 * e: Output entry; return 0 for an item, 2 for free blocks, or 1 on error. */
__noinline unsigned char bank_directory_read(char f, struct DirectoryEntry *e)
{
    unsigned char h[4], c, n = 0, quoted = 0, seen = 0, t = 0, second = 0;
    if (f >= 0 && f < CART_CHANNEL_COUNT && cart_channels[f])
        return cart_directory(f, 0, e);
    if (channel_read(f, h, 4) != 4)
        return 1;
    e->size = h[2] | ((unsigned int)h[3] << 8);
    e->remainder = h[0];
    e->name[0] = 0;
    e->type = CBM_T_OTHER;
    e->access = CBM_A_RW;
    do {
        if (channel_read(f, &c, 1) != 1)
            return 1;
        if (c == '"') {
            quoted = !quoted;
            seen = 1;
        } else if (quoted) {
            if (n < 16)
                e->name[n++] = c;
        } else if (seen && c == '<')
            e->access = CBM_A_RO;
        else if (seen && c != ' ' && c != '*') {
            if (!t)
                t = c;
            else if (!second)
                second = c;
        }
    } while (c);
    e->name[n] = 0;
    while (n && e->name[n - 1] == ' ')
        e->name[--n] = 0;
    if (!seen)
        return 2;
    if (t == 0x44)
        e->type = second == 0x49 ? CBM_T_DIR : CBM_T_DEL;
    else if (t == 0x43)
        e->type = CBM_T_CBM;
    else if (t == 0x50)
        e->type = CBM_T_PRG;
    else if (t == 0x53)
        e->type = CBM_T_SEQ;
    else if (t == 0x55)
        e->type = CBM_T_USR;
    else if (t == 0x52)
        e->type = CBM_T_REL;
    return 0;
}

#pragma code(code)
#pragma data(data)

/* The shell needs only %s, %u, %c, %% and left/right field widths.
 * Return the full length, even when the destination is truncated.
 *
 * Format the small subset of printf needed by the shell, always respecting destination capacity.
 *
 * dst: Output buffer; unused when cap is zero.
 * cap: Capacity including the terminator.
 * fmt: Format with %s, %u, %c, %% and left/right field widths.
 * ap: Argument list; return the full length even when output is truncated. */
int vsnprintf(char *dst, unsigned int cap, const char *fmt, va_list ap)
{
    unsigned int total = 0, width, len, i;
    unsigned char left, c;
    char num[6], ch;
    const char *s;
    while ((c = *fmt++)) {
        if (c != '%') {
            if (total + 1 < cap)
                dst[total] = c;
            ++total;
            continue;
        }
        left = 0;
        width = 0;
        if (*fmt == '-') {
            left = 1;
            ++fmt;
        }
        while (*fmt >= '0' && *fmt <= '9')
            width = width * 10 + *fmt++ - '0';
        c = *fmt++;
        if (c == 's') {
            s = va_arg(ap, StringPtr);
            len = strlen(s);
        } else if (c == 'u') {
            unsigned int v = va_arg(ap, unsigned int);
            i = 5;
            num[i] = 0;
            do {
                num[--i] = '0' + v % 10;
                v /= 10;
            } while (v);
            s = num + i;
            len = 5 - i;
        } else {
            ch = c == 'c' ? (char)(va_arg(ap, int)) : c;
            s = &ch;
            len = 1;
        }
        /* Emit either padding or content through the same bounded write. */
        width = width > len ? width - len : 0;
        while (width || len) {
            if ((!left && width) || !len) {
                c = ' ';
                --width;
            } else {
                c = *s++;
                --len;
            }
            if (total + 1 < cap)
                dst[total] = c;
            ++total;
        }
    }
    if (cap)
        dst[total < cap ? total : cap - 1] = 0;
    return total;
}

/* Provide the variadic wrapper for the shell bounded formatter.
 *
 * dst: Output buffer.
 * cap: Capacity including the terminator.
 * fmt: Supported format string.
 * ...: Values to format; return the untruncated length. */
int snprintf(char *dst, unsigned int cap, const char *fmt, ...)
{
    va_list ap;
    int n;
    va_start(ap, fmt);
    n = vsnprintf(dst, cap, fmt, ap);
    va_end(ap);
    return n;
}
