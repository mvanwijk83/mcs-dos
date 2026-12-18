/* Included by native-files.c. Only resident gates may call into bank 34.
 * Both slots are idle on entry. The first path is available as temporary
 * storage for directory and rename checks without displacing p1 or FS->search. */
#pragma code(mutate_code)
#pragma data(mutate_data)

__noinline void native_mkdir(void);
enum { REMOVE_FILE=0x4d, RENAME_FILE, MAKE_DIR, REMOVE_DIR, COPY_FILE, SET_ATTR, SET_TIME };

static Byte in_range(Word p, Word n)
{
    return p >= NATIVE_BASE && p < NATIVE_LIMIT && n <= NATIVE_LIMIT-p;
}

static Byte exact_path(Word addr)
{
    Byte n;
    if (!in_range(addr,1)) return INVALID;
    for (n=0; n<ABS_PATH_SIZE; ++n) {
        if (addr+n >= NATIVE_LIMIT) return INVALID;
        if (!*(char *)(addr+n)) break;
    }
    if (!n || n==ABS_PATH_SIZE || strpbrk((char *)addr,"*?=,\r")) return INVALID;
    if (!path((char *)addr,&p2)) return BADPATH;
    FS->diagnostic[1] = p2.dev;
    if (!p2.name[0] || reserved_device(p2.name)) return INVALID;
    return OK;
}

/* Return the exact match, including a host's native spelling. */
static Byte inspect_target(int *index)
{
    Byte err = native_files(CHECK_TARGET);
    if (err) return err;
    *index = NATIVE_XY;
    if (*index == -3) return DENIED;
    if (*index == -2) return BADPATH;
    return OK;
}

static Byte issue(void)
{
    Byte f, n;
    cachevalid = 0;
    if (!p2.dev) cart_command(diskcmd);
    else {
        f = statuschannel(p2.dev);
        n = strlen(diskcmd);
        POKE(144,0);
        if (!f || channel_write(f,diskcmd,n)!=n) return NODEVICE;
    }
    return native_files(MUTATION_STATUS);
}

static Byte rename_file(Word dst, Byte directory, Byte kind)
{
    Path *source = &FS->slot[0].path;
    int index;
    Byte err;
    *source = p2;
    err = exact_path(dst);
    if (err) return err;
    if (!strpbrk((char *)dst,":\\")) {
        p2.dev = source->dev;
        p2.logical = source->logical;
        strcpy(p2.dir,source->dir);
        FS->diagnostic[1] = p2.dev;
    }
    if (source->dev!=p2.dev || strcmp(source->dir,p2.dir)) return BADPATH;
    err = inspect_target(&index);
    if (err) return err;
    if (index >= 0) return EXISTS;
    if (!location_file(p2.dev,p2.dir)) return BADPATH;
    if (directory && drivemodel(p2.dev,0)==DRIVE_SOFTIEC) {
        /* Shell REN uses workspace, which contains our active native frame. */
        cachevalid = 0;
        return softiec_rename(source,(char *)directory_entries) ? OK : WRITEERR;
    }
    snprintf(diskcmd,sizeof(diskcmd),"r0:%s=%s",p2.name,source->name);
    err = issue();
    if (!err && directory && kind==1 && !mount_active(p2.dev)) {
        snprintf(diskcmd,sizeof(diskcmd),"r-h/%s/:%s",p2.name,p2.name);
        err = issue();
    }
    return err;
}

static Byte contains_path(const char *dir, const char *child, Byte n)
{
    return !strnicmp(dir,child,n) && (!dir[n] || dir[n]==0x5c);
}

/* Check physical working paths and every alias, even when RD names the
 * backing device directly. Never descend into a partition-list root. */
static Byte directory_guard(void)
{
    Path *child = &FS->slot[0].path;
    Byte i, n, dev;
    Substitution *alias;
    MemoryBlock *owner;
    BatchImage *image;
    MountRecord *record = (MountRecord *)io;
    *child = p2;
    if (!path_join(child)) return BADPATH;
    n = strlen(child->dir);
    for (i=8; i<=30; ++i) {
        alias = subst_find(i);
        dev = alias ? alias->target : i;
        if (dev!=p2.dev) continue;
        working_get(i,(char *)io);
        if (contains_path((char *)io,child->dir,n)) return BUSY;
    }
    if ((p1.dev==p2.dev && contains_path(p1.dir,child->dir,n)) ||
        (outputkind==OUTPUT_FILE && outputpath.dev==p2.dev &&
         contains_path(outputpath.dir,child->dir,n))) return BUSY;
    for (owner=memory_blocks; owner; owner=owner->next) {
        if (owner->kind!=MEMORY_BATCH) continue;
        image = (BatchImage *)memory_start(owner);
        if (image->refs && image->dev==p2.dev &&
            contains_path((char *)(image+1),child->dir,n)) return BUSY;
    }
    for (i=0; i<MOUNT_COUNT; ++i) {
        mount_get(i,record);
        if (record->dev && record->source==p2.dev && (i || !mount_active(p2.dev)) &&
            contains_path(record->dir,child->dir,n)) return BUSY;
    }
    return OK;
}

static Byte remove_dir(Byte kind)
{
    Path *child = &FS->slot[0].path;
    if (kind == FS_HOST) return host_remove(&p2,0) ? OK : DENIED;
    if (kind!=1 && kind!=4) return UNSUPPORTED;
    if (!location_list(p2.dev,child->dir)) return READERR;
    if (count) return DENIED;
    if (!location_file(p2.dev,p2.dir)) return BADPATH;
    snprintf(diskcmd,sizeof(diskcmd),kind==4 ? "s0:%s" : "rd:%s",p2.name);
    return issue();
}

static Byte set_attr(Byte flag)
{
    Byte ok;
    cachevalid = 0;
    if (!p2.dev) {
        cart_attribute(p2.name,flag ? 1 : 2);
        return native_files(MUTATION_STATUS);
    }
    if (location_kind()==FS_HOST || !location_models[location_index(p2.dev)]) return UNSUPPORTED;
    if (!fileentry(&p2)) return READERR;
    if (flag) io[entryoffset+2] |= 64;
    else io[entryoffset+2] &= 191;
    if (!rawopen(p2.dev)) return WRITEERR;
    ok = blockio(p2.dev,entrytrack,entrysector,1);
    channel_close(2);
    return ok ? OK : WRITEERR;
}

/* Open both through FOPEN, including its type, sharing and publication
 * checks. Finish closes the reader and aborts the stage on any failure. */
static Byte copy_file(Word addr)
{
    Stream *in = FS->slot, *out = FS->slot+1;
    Byte err, late;
    int n;
    NATIVE_XY = addr;
    err = native_files(COPY_SOURCE);
    if (err) return err;
    if (!in->id) return READERR;
    NATIVE_XY = addr;
    err = native_files(COPY_TARGET);
    if (!err && (!out->id || !out->writing)) err = WRITEERR;
    if (!err && !out->path.dev && FS->copycart) cart_settime(out->channel,&FS->copytime);
    if (!err) {
        do {
            POKE(144,0);
            n = channel_read(in->channel,io,120);
            if (n<0 || (PEEK(144)&0xbf)) {
                FS->diagnostic[1] = in->path.dev;
                err = READERR;
                break;
            }
            late = PEEK(144)&64;
            if (n && channel_write(out->channel,io,n)!=n) {
                err = native_files(MUTATION_STATUS);
                if (!err) err = WRITEERR;
                break;
            }
        } while (!late && n==120);
    }
    NATIVE_XY = err;
    late = native_files(COPY_FINISH);
    return err ? err : late;
}

static Byte change_target(Word address, int *index)
{
    Byte err = exact_path(address);
    if (err) return err;
    if (location_root(p2.dev,p2.dir)) return DENIED;
    err = inspect_target(index);
    if (err) return err;
    return location_file(p2.dev,p2.dir) ? OK : BADPATH;
}

/* Both gateways use this path. Keep directory creation and its prompt
 * out of the editor's call graph to avoid recursive software frames. */
static Byte delete_file(Word addr)
{
    int index;
    Byte err, type;
    if (FS->slot[0].id || FS->slot[1].id) return BUSY;
    err = change_target(addr,&index);
    if (err) return err;
    if (index<0) return MISSING;
    if (DIR_ACCESS(index)==CBM_A_RO) return DENIED;
    type = directory_entries[index].type;
    if (type<CBM_T_SEQ || type>CBM_T_USR) return BADTYPE;
    snprintf(diskcmd,sizeof(diskcmd),"s0:%s",p2.name);
    return issue();
}

static Byte change_file(Byte op, Word addr)
{
    Byte err, kind, type, *request = (Byte *)addr;
    Word first = addr, arg=0;
    int index;
    if (op!=REMOVE_DIR) {
        if (!in_range(addr,op==SET_TIME ? 9 : op==SET_ATTR ? 3 : op==COPY_FILE ? 5 : 4)) return INVALID;
        first = *(Word *)addr;
        if (op==SET_ATTR) {
            if (request[2]>1) return INVALID;
        } else if (op==SET_TIME) {
            if (!datetime_valid((DateTime *)(addr+2))) return INVALID;
        } else arg = *(Word *)(addr+2);
        if (op==COPY_FILE && request[4]!=CREATE && request[4]!=REPLACE) return INVALID;
        if (op==MAKE_DIR && arg && (arg<120 || arg>3200 || arg%40)) return INVALID;
    }
    if (FS->slot[0].id || FS->slot[1].id) return BUSY;
    if (op==COPY_FILE) {
        /* Resolve the destination before COPY_SOURCE opens its reader.
         * The normal target open still owns validation and publication. */
        err = exact_path(arg);
        if (err) return err;
        FS->copycart = !p2.dev;
        err = copy_file(addr);
        FS->copycart = 0;
        return err;
    }
    err = change_target(first,&index);
    if (err) return err;
    kind = location_kind();
    if (op==MAKE_DIR) {
        if (index>=0) return EXISTS;
        if (!p2.dev) return UNSUPPORTED;
        if (kind==4) {
            if (!arg) return INVALID;
            NATIVE_XY = arg;
            native_mkdir();
            return NATIVE_X ? OK : WRITEERR;
        }
        if (arg || (kind!=1 && kind!=FS_HOST)) return UNSUPPORTED;
        snprintf(diskcmd,sizeof(diskcmd),"md:%s",p2.name);
        return issue();
    }
    if (index<0) return MISSING;
    type = directory_entries[index].type;
    if (op!=SET_ATTR && DIR_ACCESS(index)==CBM_A_RO) return DENIED;
    if (type==CBM_T_DIR || type==CBM_T_CBM) {
        if (op!=REMOVE_DIR && op!=RENAME_FILE) return BADTYPE;
        err = directory_guard();
        if (err) return err;
        if (op==REMOVE_DIR) return remove_dir(kind);
        return rename_file(arg,1,kind);
    }
    if (op==REMOVE_DIR) return BADTYPE;
    if (type<CBM_T_SEQ || type>CBM_T_USR) return BADTYPE;
    if (op==RENAME_FILE) return rename_file(arg,0,kind);
    if (op==SET_ATTR) return set_attr(request[2]);
    if (op==SET_TIME) {
        if (p2.dev) return UNSUPPORTED;
        memcpy(CART_TEXT+32,request+2,7);
        cart_attribute(p2.name,3);
        cachevalid = 0;
        return native_files(MUTATION_STATUS);
    }
    return UNSUPPORTED;
}

static __noinline void delete_dispatch(void)
{
    Byte quiet = optionalheader, err;
    optionalheader = 1;
    memset(FS->diagnostic,0,5);
    err = delete_file(NATIVE_XY);
    FS->diagnostic[0] = err;
    optionalheader = quiet;
    NATIVE_A = err;
}

static __noinline void mutate_dispatch(void)
{
    Byte quiet = optionalheader;
    if (NATIVE_A==REMOVE_FILE) {
        delete_dispatch();
        return;
    }
    optionalheader = 1;
    memset(FS->diagnostic,0,5);
    NATIVE_A = FS->diagnostic[0] = change_file(NATIVE_A,NATIVE_XY);
    optionalheader = quiet;
}
