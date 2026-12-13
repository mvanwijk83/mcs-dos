/* Shared between the native service and file banks during one invocation. */
typedef unsigned char Byte;
typedef unsigned int Word;
enum { OK, INVALID, BADHANDLE, MISSING, BADPATH, EXISTS, BADTYPE, DENIED,
       BUSY, UNSUPPORTED, NODEVICE, FULL, READERR, WRITEERR, PUBLISH, ENDSEARCH, RANGE };
enum { READING, CREATE, REPLACE, APPEND };
typedef struct Stream {
    Path path;
    Byte id, channel, writing, failed, type;
    unsigned long position;
    char target[17], backup[17];
} Stream;
typedef struct FileState {
    Stream slot[2];
    Path search;
    char after[17];
    Byte searching;
#ifdef NATIVE_DEV
    Byte probeDevice, probeModel, probeWrite;
#endif
    char target[17], backup[17]; /* stdout uses outputpath for the stage */
    Byte next, diagnostic[5], copied, remainder, softiec;
} FileState;
typedef char FileStateFits[sizeof(FileState) <= sizeof(workspace)-304 ? 1 : -1];
#define FS ((FileState *)(workspace + 304))
