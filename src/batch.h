#ifndef MCS_BATCH_H
#define MCS_BATCH_H
/* Source and expanded statements are separate: a command may overwrite every
 * ordinary shell scratch buffer. Frames contain offsets, never scratch pointers. */
#define BATCHTEXT 256
#define BATCHDEPTH 8
#define BATCHLOOPS 1
#define FORMARK 1
typedef struct BatchFrame {
    unsigned int pos, end, body;
    unsigned char loop;
} BatchFrame;
typedef struct BatchLoop {
    Path location;
    unsigned int next, end;
    unsigned char variable, active, wildcard, started, prefix, quoted;
    char last[17], value[LINE];
} BatchLoop;
extern char batchtext[BATCHTEXT + 1], batchargs[LINE];
extern unsigned char batchparam[10], batchdepth, batchio;
extern unsigned char batchraw[(BATCHTEXT + 7) / 8];
extern BatchFrame batchframes[BATCHDEPTH];
extern BatchLoop batchloops[BATCHLOOPS];
/* Source keys and continuation records live in the user arena. */
typedef struct BatchImage {
    unsigned int refs;
    unsigned char dev, dirlength;
} BatchImage;
typedef struct BatchSaved {
    struct MemoryBlock *previous, *image;
    unsigned int pos, textlength;
    unsigned char arglength, depth, loop, echo;
    unsigned char param[10];
} BatchSaved;
void callcmd(void);
int batch_return(void);
void batch_cache_clear(void);
void batch_reset(void);
void batch_begin(void);
void batch_parameters(unsigned char implicit);
unsigned char batch_next(void);
unsigned char shell_expand(const char *src, unsigned int length, char *dst, unsigned int capacity);
unsigned char batch_for_next(unsigned char slot);
void choicecmd(const char *text);
void shell_beep(unsigned int ms);
unsigned char clock_snapshot(DateTime *dt);
unsigned char batch_leaf(unsigned int begin, unsigned int end);
#endif
