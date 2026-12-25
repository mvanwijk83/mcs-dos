/* CLOCK's screen is the shell's relocated 40-column text screen. Writes
 * reach RAM beneath KERNAL. Never read or modify the console cursor. */
#include <resident.h>
#include "clock.h"

static ClockSeed seed;
#define now seed.time
#define locale seed.country
#define row ((volatile Byte *)0xe3c0)
#define colors ((volatile Byte *)0xdbc0)
static unsigned long stamp;
static Byte refresh, pending, fraction;

static unsigned long ticks(void)
{
    return __asm {
        jsr $ffde
        sta accu
        stx accu+1
        sty accu+2
        lda #0
        sta accu+3
    };
}

static Byte leap(Word y)
{
    return !(y%4) && (y%100 || !(y%400));
}

static void nextMinute(void)
{
    static const Byte days[]={31,28,31,30,31,30,31,31,30,31,30,31};
    if (++now.minute<60) return;
    now.minute=0;
    if (++now.hour<24) return;
    now.hour=0;
    if (++now.day<=days[now.month-1] || (now.month==2 && now.day==29 && leap(now.year))) return;
    now.day=1;
    if (++now.month==13) { now.month=1; ++now.year; }
}

static void elapsedMinute(void)
{
    if (++refresh==5) { refresh=0; pending=1; }
    if (++seed.minutes==60) {
        seed.minutes=0;
        if (++seed.elapsedHours==1000) seed.elapsedHours=0;
    }
}

/* RDTIM wraps once a day. Retain the fractional second across prompt
 * redraws and catch up whole seed.minutes cheaply after a long command. */
static Byte advance(void)
{
    unsigned long t=ticks(), delta=t-stamp;
    Byte redraw=0;
    if (t<stamp) delta+=5184000UL;
    stamp=t;
    delta+=fraction;
    while (delta>=3600) { delta-=3600; nextMinute(); elapsedMinute(); redraw=1; }
    while (delta>=60) {
        delta-=60;
        if (++seed.seconds==60) {
            seed.seconds=0;
            elapsedMinute();
            redraw=1;
        }
        if (++now.second==60) {
            now.second=0;
            nextMinute();
            redraw=1;
        }
    }
    fraction=(Byte)delta;
    return redraw;
}

static void two(Byte pos, Byte n)
{
    row[pos]=48+n/10;
    row[pos+1]=48+n%10;
}

static void separator(void)
{
    row[20]=seed.option[BLINK] && (seed.seconds&1) ? 32 : locale.timesep;
}

static void draw(void)
{
    /* Gregorian month offsets, Sunday first. Glyphs are mixed-case VIC codes. */
    static const Byte offsets[]={0,3,2,5,0,3,5,1,4,6,2,4};
    static const Byte names[]={83,21,14,77,15,14,84,21,5,87,5,4,84,8,21,70,18,9,83,1,20};
    static const Byte label[]={85,16,20,9,13,5};
    Word y=now.year;
    Byte i,day,h=now.hour,year=locale.order==2 ? 5 : 11;
    Byte start=seed.elapsedHours>=100 ? 32 : seed.elapsedHours>=10 ? 33 : 34;
    if (now.month<3) --y;
    day=3*((y+y/4-y/100+y/400+offsets[now.month-1]+now.day)%7);
    for (i=0;i<40;++i) {
        row[i]=32;
        colors[i]=seed.option[TEXT];
    }
    for (i=17;i<23;++i) colors[i]=seed.option[ACCENT];
    for (i=start;i<39;++i) colors[i]=seed.option[ACCENT];
    for (i=0;i<3;++i) row[i+1]=names[day+i];
    two(year,now.year/100);
    two(year+2,now.year%100);
    /* Separate stores: a chained assignment can read back KERNAL ROM. */
    if (locale.order==2) {
        row[9]=locale.datesep;
        row[12]=locale.datesep;
        two(10,now.month); two(13,now.day);
    } else {
        row[7]=locale.datesep;
        row[10]=locale.datesep;
        two(5,locale.order ? now.day : now.month);
        two(8,locale.order ? now.month : now.day);
    }
    if (!locale.hours) {
        row[23]=h<12 ? 1 : 16;
        colors[23]=seed.option[ACCENT];
        h%=12;
        if (!h) h=12;
    }
    two(18,h); separator(); two(21,now.minute);
    for (i=0;i<6;++i) row[start-7+i]=label[i];
    if (start==32) row[32]=48+seed.elapsedHours/100;
    if (start<=33) two(33,seed.elapsedHours%100);
    else row[34]=48+seed.elapsedHours;
    row[35]=8; two(36,seed.minutes); row[38]=13;
}

Byte resident(void)
{
    if (dosevent==DOSINIT) {
        stamp=ticks();
        return 0;
    }
    if (dosevent==DOSINVOKE) {
        Byte i,result,values[OPTIONS];
        for (i=0;i<OPTIONS;++i) values[i]=UNCHANGED;
        for (i=1;i<dosinvargc;++i) {
            result=option(dosinvargv[i],values);
            if (result) return dosinvargc==2 ? result : DOSBADARGS;
        }
        for (i=0;i<OPTIONS;++i)
            if (values[i]!=UNCHANGED) seed.option[i]=values[i];
        return DOSHANDLED;
    }
    if (dosevent==DOSMESSAGE) {
        Byte i;
        if (doscommand!=1 || dosmsglen!=OPTIONS) return DOSINVALID;
        for (i=0;i<OPTIONS;++i)
            if (dosmsgptr[i]!=UNCHANGED && dosmsgptr[i]>(i==BLINK ? 1 : 15)) return DOSINVALID;
        for (i=0;i<OPTIONS;++i)
            if (dosmsgptr[i]!=UNCHANGED) seed.option[i]=dosmsgptr[i];
        return 0;
    }
    if (dosevent==DOSFILEIO) {
        /* Keep the odd-sized record out of Oscar64's aligned static
         * frames, whose offsets would otherwise vary by load address. */
        static DosDateTime sample;
        Byte result;
        dosgetcountry(&locale);
        result=dosgetdatetime(&sample);
        advance();
        if (!result) now=sample;
        pending=0;
        draw();
        return 0;
    }
    if (advance() || dosevent==DOSPROMPT) draw();
    else if (seed.option[BLINK]) separator();
    return pending ? DOSREQUESTIO : 0;
}
