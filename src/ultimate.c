/* Synchronous Ultimate service. The command owns the interface until ACK.
 * Never call output, IEC or a resident listener while a FIFO is live. */
#include "core.h"
#include "ultimate.h"
#pragma code(ultimate_code)
#pragma data(ultimate_data)

#define SEND(v) POKE(ultimatebase+1,(v))

static int wait_port(UByte mask, UByte value, unsigned int ticks)
{
    clock_t start=clock();
    while ((PEEK(ultimatebase)&mask)!=value)
        if ((clock_t)(clock()-start)>=ticks) return 0;
    return 1;
}

static int begin_request(UByte target, UByte cmd)
{
    if (!ultimatebase || PEEK(ultimatebase+1)!=0xc9) return U_MISSING;
    if (!wait_port(0xfd,0,CLOCKS_PER_SEC)) return U_BUSY;
    SEND(target);
    SEND(cmd);
    return U_OK;
}

/* HTTP status can contain 256 bytes of headers. Keep only the prefix.
 * Reject multipart replies for these small, individually selected fields. */
static int receive(UByte http)
{
    unsigned int n=0,s=0;
    POKE(ultimatebase,1);
    if (!wait_port(0x22,0x20,(http?15:2)*CLOCKS_PER_SEC)) goto cancel;
    if (PEEK(ultimatebase)&16) goto cancel;
    while (PEEK(ultimatebase)&128) {
        if (n==sizeof(US->data)-1) goto cancel;
        US->data[n++]=PEEK(ultimatebase+2);
    }
    US->length=n;
    US->data[n]=0;
    while (PEEK(ultimatebase)&64) {
        if (s==256) goto cancel;
        /* Store every byte. Oscar64 can elide the destructive port read
         * when the result is discarded, leaving the FIFO nonempty. */
        US->status[s<sizeof(US->status)-1?s:sizeof(US->status)-1]=PEEK(ultimatebase+3);
        ++s;
    }
    US->status[s<sizeof(US->status)?s:sizeof(US->status)-1]=0;
    POKE(ultimatebase,2);
    if (!wait_port(0xfd,0,2*CLOCKS_PER_SEC)) return U_TIMEOUT;
    if (http) {
        static const char prefix[]={72,84,84,80,47,49,46,0};
        return s>=13 && !strncmp(US->status,prefix,7) &&
            !strncmp(US->status+8," 200 ",5) ? U_OK : U_HTTP;
    }
    return s>=2 && US->status[0]==48 && US->status[1]==48 ? U_OK : U_FORMAT;
cancel:
    POKE(ultimatebase,4);
    return U_TIMEOUT;
}

static int discover(void)
{
    UByte n,i,j,r;
    char num[4];
    r=begin_request(6,1);
    if (r) return r;
    r=receive(0);
    if (r || !US->length) return U_HTTP;
    r=begin_request(3,2);
    if (r) return r;
    r=receive(0);
    if (r || US->length!=1) return U_NETWORK;
    n=US->data[0];
    for (i=0;i<n;++i) {
        r=begin_request(3,5);
        if (r) return r;
        SEND(i);
        r=receive(0);
        if (r==U_TIMEOUT) return r;
        if (r || US->length!=12 || !US->data[0] || (UByte)(US->data[0])>=224) continue;
        US->ip[0]=0;
        for (j=0;j<4;++j) {
            if (j) strcat(US->ip,".");
            snprintf(num,sizeof(num),"%u",(unsigned int)(UByte)(US->data[j]));
            strcat(US->ip,num);
        }
        return U_OK;
    }
    return U_NETWORK;
}

/* Escape spaces and slashes within individual URL components. */
static void component(const char *p)
{
    UByte c;
    while ((c=*p++)) {
        if (c==32 || c==47) {
            SEND(37); SEND(50); SEND(c==32?48:70);
        } else SEND(c>=193 && c<=218 ? c-128 : c>=65 && c<=90 ? c+32 : c);
    }
}

static __noinline int exchange(UByte op)
{
    static const char *const groups[]={"U64 Specific Settings","SoftIEC Drive Settings",
                                       "Drive A Settings","Drive B Settings"};
    static const char *const items[]={"Turbo Control","CPU Speed","Joystick Swapper",
        "IEC Drive","Soft Drive Bus ID","Drive Type","Drive Bus ID","Drive Type","Drive Bus ID"};
    UByte r,handle,close,f=US->field;
    if (!US->network) {
        r=discover();
        if (r) return r;
        US->network=1;
    }
    r=begin_request(6,0x11);
    if (r) return r;
    SEND(op==U_READ?1:2);
    component(US->ip);
    SEND(47); component("v1"); SEND(47);
    if (op==U_RESET || op==U_POWEROFF) {
        component(op==U_RESET?"machine:reset":"machine:poweroff");
    } else {
        component("configs"); SEND(47);
        component(groups[f<U_SOFT?0:(f-1)/2]); SEND(47);
        component(items[f]);
        if (op==U_WRITE) {
            component("?value=");
            component(US->value);
        }
    }
    r=receive(0);
    if (r || US->length!=1) return U_HTTP;
    handle=US->data[0];
    r=begin_request(6,0x32);
    if (r) return r;
    SEND(handle); SEND(255);
    r=receive(1);
    /* Free only our own header. Preserve the HTTP body across its empty
     * acknowledgement by saving the first byte and length. */
    char first=US->data[0];
    unsigned int length=US->length;
    close=begin_request(6,0x12);
    if (!close) {
        SEND(handle);
        close=receive(0);
        if (US->length) close=U_FORMAT;
    }
    US->data[0]=first;
    US->length=length;
    return r?r:close;
}

static char *skip_space(char *p)
{
    while (*p && (UByte)*p<=32) ++p;
    return p;
}

static char *field(const char *name)
{
    for (char *p=US->data;*p;++p) {
        if (*p!='"') continue;
        UByte i=1;
        while (name[i] && name[i]==p[i]) ++i;
        if (!name[i]) {
            char *end=skip_space(p+i);
            if (*end==':') return skip_space(end+1);
        }
    }
    return 0;
}

/* Only scalar ASCII fields from known endpoints. Require an empty errors
 * list and use the exact advertised enum spelling, including leading spaces. */
static __noinline int decode(UByte op)
{
    char *p,*q;
    UByte c;
    for (p=US->data;*p;++p) {
        c=*p;
        if (c>=97 && c<=122) *p=c-32;
        else if (c>=65 && c<=90) *p=c+128;
    }
    if (p-US->data!=US->length || *skip_space(US->data)!='{') return U_FORMAT;
    p=field("\"errors\"");
    if (!p || *p!='[' || *skip_space(p+1)!=']') return U_HTTP;
    if (op!=U_READ) return U_OK;
    p=field("\"current\"");
    if (!p) return U_FORMAT;
    if (*p=='"') q=strchr(++p,'"');
    else {
        q=p;
        while (*q>='0' && *q<='9') ++q;
    }
    if (!q || q==p || q-p>=sizeof(US->current)) return U_FORMAT;
    memcpy(US->current,p,q-p);
    US->current[q-p]=0;
    if (!US->value[0] || US->field==U_ID_A || US->field==U_ID_B || US->field==U_SOFT_ID) return U_OK;
    p=field("\"values\"");
    if (!p || *p!='[') return U_FORMAT;
    for (;;) {
        p=skip_space(p+1);
        if (*p!='"') break;
        q=strchr(++p,'"');
        if (!q) return U_FORMAT;
        char *start=skip_space(p);
        if (q-start==strlen(US->value) && !strncmp(start,US->value,q-start) && q-p<sizeof(US->value)) {
            memcpy(US->value,p,q-p);
            US->value[q-p]=0;
            return U_OK;
        }
        p=skip_space(q+1);
        if (*p!=',') break;
    }
    return U_CHOICE;
}

__noinline int bank_ultimate_service(UByte op)
{
    static const UByte cmd[]={0x29,0x31,0x33,0x30,0x32,0x29,6};
    UByte r;
    if (op<=U_REBOOT) {
        r=begin_request(4,cmd[op]);
        if (r) return r;
        /* GET_DRVINFO flag 1 reads the running drive's RAM. Flag 0
         * reports its assigned ID even while the drive ROM is booting. */
        if (op==U_DRIVES) SEND(1);
        if (op==U_DRIVE_CONFIG) SEND(0);
        r=receive(0);
        if (!r && (op==U_DRIVES || op==U_DRIVE_CONFIG)) {
            if (!US->length || US->length>sizeof(US->drives) ||
                US->length!=1+3*(UByte)(US->data[0])) return U_FORMAT;
            memcpy(US->drives,US->data,US->length);
        }
        return r;
    }
    if (op>U_WRITE || US->field>U_ID_B) return U_FORMAT;
    r=exchange(op);
    if (r) return r;
    return decode(op);
}
