/* Only a new installation needs the deferred payload and fixups. */
int preload(void)
{
    Byte i,values[OPTIONS];
    if (dosfindtsr(CSIG,0)) return DOSLOADSHORT;
    for (i=0;i<OPTIONS;++i) values[i]=UNCHANGED;
    for (i=1;i<dospreargc;++i)
        if (option(dospreargv[i],values)) return DOSLOADSHORT;
    return DOSLOADFULL;
}

static Byte help(void)
{
    return doswrite("CLOCK.EXE - Clock widget for MCS-DOS\n"
                    "(C)2026 MCS Labs\n\nUsage:\n"
                    "  CLOCK [/TEXT:n] [/ACCENT:n] [/BLINK:n]\n"
                    "  CLOCK /Q or /QUIT\n\nOptions:\n"
                    "  /TEXT    Standard text color (0-15)\n"
                    "  /ACCENT  Accent color (0-15)\n"
                    "  /BLINK   0 off, 1 on\n"
                    "  /QUIT    Remove CLOCK\n");
}

int main(void)
{
    DosKeepMove k;
    ClockSeed *s;
    Byte options[OPTIONS];
    Byte id=dosfindtsr(CSIG,0),argc=dosgetargc(),i,reply,err;
    char arg[16];
    for (i=0;i<OPTIONS;++i) options[i]=UNCHANGED;
    for (i=1;i<argc;++i) {
        if (dosgetarg(i,arg,sizeof(arg))) goto invalid;
        err=option(arg,options);
        if (!err) continue;
        if (argc==2 && err==DOSPASSTHROUGH) return help();
        if (argc==2 && err==DOSTERMINATE) return id ? dosremovetsr(id) : 0;
        goto invalid;
    }
    if (id) {
        if (argc==1) return doswrite("CLOCK.EXE: Already installed\n");
        err=doscalltsr(id,1,options,OPTIONS,&reply);
        if (!err && !reply) return 0;
        doswrite("Cannot update CLOCK\n");
        return 1;
    }
    if (!dosloaded()) goto invalid;
    s=(ClockSeed *)(dosdeferred()+SEED_OFFSET);
    err=dosgetdatetime(&s->time);
    if (err || dosgetcountry(&s->country)) {
        doswrite(err==DOSBUSY ? "Clock busy\n" : "No clock available\n");
        return 1;
    }
    for (i=0;i<OPTIONS;++i)
        s->option[i]=options[i]!=UNCHANGED ? options[i] :
            (i==BLINK ? 0 : *(volatile Byte *)646);
    /* The deferred image has zeroed counters. Keep those if there was
     * no boot clock or the user has since set the clock backwards. */
    {
        DosDateTime boot;
        Elapsed age;
        int days;
        if (!dosgetbootdatetime(&boot) && (days=elapsed(&boot,&s->time,&age))>=0) {
            Word h=(Word)days*24+age.hour;
            while (h>=1000) h-=1000;
            s->elapsedHours=h;
            s->minutes=age.minute;
            s->seconds=age.second;
        }
    }
    k.keep.signature=CSIG;
    k.keep.image=dosdeferred();
    k.keep.length=PAYLOAD_SIZE;
    k.keep.entry=0;
    k.keep.fixups=dosdeferred()+PAYLOAD_SIZE;
    k.keep.count=FIXUP_COUNT;
    k.keep.events=DOSINIT|DOSPROMPT|DOSTIMER|DOSFILEIO|DOSMESSAGE|DOSINVOKE;
    k.keep.interval=60;
    k.view.top=0;
    k.view.height=24;
    k.pointers=0;
    k.count=k.required=0;
    err=doskeepmove(&k);
    doswrite(err==DOSBUSY ? "Viewport already owned\n" : "Cannot install CLOCK\n");
    return 1;
invalid:
    doswrite("Invalid option. Use CLOCK /?\n");
    return 1;
}
