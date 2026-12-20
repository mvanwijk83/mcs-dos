#ifndef MCS_ULTIMATE_H
#define MCS_ULTIMATE_H
/* Private bank interface. The caller owns scratch for the entire transaction
 * series. No pointers to either ROM window cross the gate. */
typedef unsigned char UByte;
enum { U_DRIVES, U_OFF_A, U_OFF_B, U_ON_A, U_ON_B, U_DRIVE_CONFIG, U_REBOOT,
       U_RESET, U_POWEROFF, U_READ, U_WRITE };
enum { U_TURBO, U_SPEED, U_JOY, U_SOFT, U_SOFT_ID,
       U_MODEL_A, U_ID_A, U_MODEL_B, U_ID_B };
enum { U_OK, U_MISSING, U_BUSY, U_TIMEOUT, U_NETWORK, U_HTTP, U_FORMAT, U_CHOICE };
typedef struct Ultimate {
    char ip[16], current[32], value[32];
    UByte field, network, drives[16];
    unsigned int length;
    char status[20], data[736];
} Ultimate;
typedef char UltimateFits[sizeof(Ultimate)<=COMMAND_SCRATCH_SIZE ? 1 : -1];
#define US ((Ultimate *)workspace)
int ultimate_service(UByte operation);
void uctrlcmd(void);
#endif
