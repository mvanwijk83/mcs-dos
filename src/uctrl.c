#include "core.h"
#include "ultimate.h"
#pragma code(uctrl_code)
#pragma data(uctrl_data)


/* Only request values from these tables, never pass arbitrary input to REST. */
static const char *const models[]={"1541","1571","1581",0};
static const char *const joystick[]={"NORMAL","SWAP","WASD1","WASD2",0};
static const char *const ports[]={"Normal","Swapped","WASD Port 1","WASD Port 2"};

static int lookup(const char *v,const char *const *list)
{
    /* Oscar64 can reuse a pointer advanced inside stricmp on the next
     * iteration. Index both tokens from the beginning for every candidate. */
    UByte i,j;
    for (i=0;list[i];++i) {
        const char *name=list[i];
        for (j=0;v[j] && toupper(v[j])==name[j];++j) {}
        if (!v[j] && !name[j]) return i;
    }
    return 255;
}

static int request(UByte op)
{
    static const char *const problems[]={"","Ultimate UCI unavailable","Ultimate UCI busy",
        "UCI timeout or long reply","No active network address","Ultimate HTTP request failed",
        "Unexpected Ultimate reply","Unsupported setting"};
    UByte r=ultimate_service(op);
    if (!r) return 1;
    error(problems[r]);
    return 0;
}

/* Probe all settings before the first write. Keep requested values locally
 * across calls since the service reuses current/value on each request. */
static int read_setting(UByte field,const char *value)
{
    US->field=field;
    strcpy(US->value,value);
    return request(U_READ);
}

static int write_setting(UByte field,const char *value)
{
    US->field=field;
    strcpy(US->value,value);
    if (!request(U_WRITE) || !read_setting(field,"")) return 0;
    if (!strcmp(US->current,value)) return 1;
    error("Setting not applied");
    return 0;
}

static int invalid(void)
{
    error(SYSOUT_INVALID_PARAM);
    return 0;
}

static int joy(const char *v)
{
    UByte i;
    const char *value="";
    if (v) {
        i=lookup(v,joystick);
        if (i==255) return invalid();
        value=ports[i];
    }
    if (!read_setting(U_JOY,value)) return 0;
    if (!v) {
        outs("Joystick ports: ");
        say(US->current);
        return 1;
    }
    return !strcmp(US->current,value) || write_setting(U_JOY,value);
}

static int turbo(const char *v)
{
    UByte off=v && !strcmp(v,"0"),change;
    const char *mode=off?"Off":"Manual";
    char speed[8];
    if (v && !off) {
        if (strlen(v)>3 || *v=='0') return invalid();
        for (const char *p=v; *p; ++p) if (*p<'0' || *p>'9') return invalid();
    }
    if (!read_setting(U_TURBO,v?mode:"")) return 0;
    change=strcmp(US->current,mode)!=0;
    if (!v) {
        off=!strcmp(US->current,"Off");
        if (off) { say("Turbo disabled, 1 MHz"); return 1; }
        if (!read_setting(U_SPEED,"")) return 0;
        char *p=US->current;
        while (*p==' ') ++p;
        print("Turbo %s, %s MHz\n",change?"software-controlled":"enabled",p);
        return 1;
    }
    if (!off) {
        if (!read_setting(U_SPEED,v)) return 0;
        if (strlen(US->value)>=sizeof(speed)) return invalid();
        strcpy(speed,US->value);
        if (strcmp(US->current,speed) && !write_setting(U_SPEED,speed)) return 0;
    }
    return !change || write_setting(U_TURBO,mode);
}

static int bus(const char *s)
{
    if (!s) return 255;
    if (!strcmp(s,"8")) return 8;
    if (!strcmp(s,"9")) return 9;
    if (!strcmp(s,"10")) return 10;
    if (!strcmp(s,"11")) return 11;
    return 254;
}

/* A cached status channel can be closed. An open output, batch, mount or
 * SUBST mapping must survive the command, so reject rather than detach. */
static int in_use(UByte dev)
{
    UByte i;
    MemoryBlock *b;
    if (dev<8 || dev>30) return 0;
    if ((outputkind==OUTPUT_FILE && outputpath.dev==dev) || mount_active(dev)) return 1;
    for (i=0;i<SUBST_COUNT;++i)
        if (substitutions[i].dev && substitutions[i].target==dev) return 1;
    for (i=1;i<MOUNT_COUNT;++i)
        if (ram_byte(&mounts[i].dev)==dev) return 1;
    for (b=memory_blocks;b;b=b->next) {
        if (b->kind==MEMORY_BATCH) {
            BatchImage *image=(BatchImage *)memory_start(b);
            if (image->refs && image->dev==dev) return 1;
        }
    }
    return batchloops[0].active && batchloops[0].location.dev==dev;
}

static void forget(UByte dev)
{
    UByte i;
    if (dev<8 || dev>30) return;
    for (i=0;i<2;++i) if (cmddev[i]==dev) {
        channel_close(14+i);
        cmddev[i]=0;
    }
    working_clear(dev);
    location_models[location_index(dev)]=0;
    if (clockdevice==dev) clockkind=0;
}

static int prepare(UByte old,UByte dest)
{
    if (dest && dest!=old && (subst_find(dest) || drivepresent(dest))) {
        snprintf(fmtbuf,sizeof(fmtbuf),"IEC bus ID %u already assigned.",dest);
        error(fmtbuf);
        return 0;
    }
    if (in_use(old) || in_use(dest)) {
        error("Drive in use");
        return 0;
    }
    batch_cache_clear();
    cachevalid=0;
    nav_invalidate();
    forget(old);
    if (dest!=old) forget(dest);
    return 1;
}

enum { POWER_OFF, POWER_ON, KEEP_POWER };

static int softiec(UByte power,const char *v)
{
    UByte uci=v && !stricmp(v,"UCI");
    UByte id=uci?0:bus(v),old,change,enabled,dest;
    const char *mode=uci?"UCI Only":power==KEEP_POWER?"":power?"Enabled":"Disabled";
    if (id==254 || (uci && !power)) return invalid();
    if (!read_setting(U_SOFT,mode)) return 0;
    enabled=!strcmp(US->current,"Enabled");
    change=*mode && strcmp(US->current,mode)!=0;
    if (!*mode && !v && !strcmp(US->current,"UCI Only")) { say("SoftIEC enabled (UCI only)."); return 1; }
    if (!read_setting(U_SOFT_ID,"")) return 0;
    old=atoi(US->current);
    if (old<8 || old>30) return invalid();
    if (!*mode && !v) {
        print("SoftIEC %s on bus %u.\n",enabled?"enabled":"disabled",old);
        return 1;
    }
    /* An ID alone updates the stored bus number even in UCI-only mode. */
    if (!*mode) power=enabled;
    dest=power && !uci ? (v?id:old) : 0;
    if (!change && (!v || uci || id==old)) return 1;
    if (!prepare(enabled?old:0,dest)) return 0;
    /* Disable before changing a dormant address, so it never goes live. */
    if (!power && change && !write_setting(U_SOFT,mode)) return 0;
    if (v && !uci && old!=id && !write_setting(U_SOFT_ID,v)) return 0;
    if (!power) return 1;
    return !change || write_setting(U_SOFT,mode);
}

static int disk(UByte b,UByte power,const char *number,UByte model)
{
    UByte id=bus(number),field=b?U_MODEL_B:U_MODEL_A;
    UByte *d=US->drives+1+3*b;
    UByte old,on,type,move;
    if (id==254) return invalid();
    if (!request(U_DRIVES)) return 0;
    if (b>=US->drives[0] || d[0]>3) {
        error("Drive unavailable");
        return 0;
    }
    type=d[0]; old=d[1]; on=d[2];
    if (power==KEEP_POWER && !number && model==255) {
        print("Drive %s: %s, IEC bus ID %u%s\n",b?"B":"A",type<3?models[type]:"?",old,on?"":" (disabled)");
        return 1;
    }
    if (power==KEEP_POWER) power=on;
    if (model==type) model=255;
    /* A reset or power-on uses the configured address, which can differ
     * from the running drive's effective address. */
    if (!number && model==255 && power==on) return 1;
    if (number || model!=255 || power) {
        if (!request(U_DRIVE_CONFIG)) return 0;
        if (b>=US->drives[0]) { error("Drive unavailable"); return 0; }
        if (!number) id=d[1];
        if (id<8 || id>11) return invalid();
    }
    move=number && id!=d[1];
    if (!move && model==255 && power==on) return 1;
    if (model!=255 && !read_setting(field,models[model])) return 0;
    if (move && !read_setting(field+1,"")) return 0;
    /* A configuration write can wake a drive even when OFF was requested. */
    if (!prepare(on?old:0,power || move || model!=255?id:0)) return 0;
    if (move && !write_setting(field+1,number)) return 0;
    if (model!=255 && !write_setting(field,models[model])) return 0;
    if (model!=255 || move) {
        if (!request(U_DRIVE_CONFIG)) return 0;
        if (b>=US->drives[0]) { error("Drive unavailable"); return 0; }
    }
    if (power && !d[2]) {
        if (d[1]!=id) { error("Drive ID not applied"); return 0; }
        if (!request(U_ON_A+b) || !request(U_DRIVE_CONFIG)) return 0;
    } else if (!power && d[2]) {
        if (!request(U_OFF_A+b) || !request(U_DRIVE_CONFIG)) return 0;
    }
    if (b<US->drives[0] && (model==255 || d[0]==model) &&
        d[2]==power && (id==255 || d[1]==id)) return 1;
    error("Drive setting not applied");
    return 0;
}

__noinline void bank_uctrlcmd(void)
{
    static const char *const switches[]={"/RESET","/REBOOT","/OFF","/J","/T","/A","/B","/S",0};
    static const UByte actions[]={U_RESET,U_REBOOT,U_POWEROFF};
    static const char *const states[]={"OFF","ON",0};
    char *s,*v,*number=0,*next;
    UByte power=KEEP_POWER,model=255,k,state;
    US->network=US->field=0;
    if (argc==1) {
        if (!disk(0,KEEP_POWER,0,255)) return;
        if (US->drives[0]>1 && US->drives[4]<=3) disk(1,KEEP_POWER,0,255);
        if (!turbo(0) || !softiec(KEEP_POWER,0)) return;
        joy(0);
        return;
    }
    if (argc!=2) { invalid(); return; }
    s=args[1];
    v=strchr(s,':');
    if (v) {
        *v++=0;
        if (!*v) { invalid(); return; }
    }
    k=lookup(s,switches);
    if (k<3) {
        if (v) invalid();
        else request(actions[k]);
        return;
    }
    if (k==3) { joy(v); return; }
    if (k==4) { turbo(v); return; }
    if (k==255) { invalid(); return; }
    /* Power, model and address have disjoint spellings. Validate the
     * whole list before requesting any hardware state. */
    while (v) {
        next=strchr(v,',');
        if (next) *next++=0;
        state=lookup(v,states);
        if (state!=255) {
            if (power!=KEEP_POWER) { invalid(); return; }
            power=state;
        } else if (k!=7 && (state=lookup(v,models))!=255) {
            if (model!=255) { invalid(); return; }
            model=state;
        } else {
            if (number) { invalid(); return; }
            number=v;
        }
        v=next;
    }
    if (k==7) softiec(power,number);
    else disk(k-5,power,number,model);
}
