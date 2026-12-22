/* On-machine byte layout shared by the resident and relocation banks. */
typedef struct Resident {
    Byte signature[4];
    Word entry;
    Byte events;
} Resident;
typedef struct Keep {
    Byte signature[4];
    Word image, length, entry, table, count;
    Byte events;
} Keep;
typedef struct MoveRequest {
    Keep keep;
    Byte interval, top, height;
    Word pointers;
    Byte count, required;
} MoveRequest;
