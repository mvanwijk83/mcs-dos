#ifndef MCS_NATIVE_H
#define MCS_NATIVE_H
/* Native frame in idle command scratch. Bytes 2..143 are the suspended
 * shell's ZP, 144..145 the API vector, 146 the entry SP, 147..149 A/X/Y,
 * 150..151 the tail pointer, 152 the token offset and 162..303 app ZP. */
#define NATIVE_BASE (*(unsigned int *)(workspace + 160))
#define NATIVE_LIMIT (*(unsigned int *)workspace)
#define NATIVE_TAIL (*(char **)(workspace + 150))
#define NATIVE_FIRST workspace[152]
#define NATIVE_KEEP workspace[153]
#define NATIVE_MINOR 0
__noinline void native_enter(unsigned int limit);
#define NATIVE_A workspace[147]
#define NATIVE_X workspace[148]
#define NATIVE_Y workspace[149]
#define NATIVE_XY (*(unsigned int *)(workspace + 148))
#define FILE_BEGIN 0xf0
#define FILE_END 0xf1
#define FILE_SCAN 0xf2
__noinline void native_mutate(void);
__noinline unsigned char native_files(unsigned char op);
#endif
