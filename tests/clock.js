// Run CLOCK's actual callback with deterministic KERNAL ticks and RTC reads.
const fs=require('fs'), {tool}=require('./setup');
const cells=JSON.parse(fs.readFileSync('assets/clock4.petmate')).framebufs[0].framebuf[24];
const source=fs.readFileSync('apps/clock/resident.c','utf8')
    .replace('#include "clock.h"','#include "../apps/clock/clock.h"')
    .replace(/static unsigned long ticks\(void\)[\s\S]*?\n\}/,`
static unsigned long jiffies;
static DosDateTime rtc;
static Byte fail, reads;
static unsigned long ticks(void) {return jiffies;}
static Byte sampleClock(DosDateTime *d) { ++reads; if(fail)return 2; *d=rtc; return 0; }
#define dosgetcountry(p) ((p)->timesep=46)
#define dosgetdatetime(p) sampleClock(p)
`);
const file='build/test-clock.c';
fs.writeFileSync(file,source+`
Byte dosevent,dosid,doscommand;
static const Byte cells[]={${cells.map(c=>c.code)}};
static const Byte palette[]={${cells.map(c=>c.color)}};
static Byte event(Byte e){dosevent=e;return resident();}
int main(void)
{
    Byte i;
    now.year=2026; now.month=12; now.day=17; now.hour=22; now.minute=39;
    locale.order=1; locale.datesep=45; locale.timesep=58; locale.hours=1;
    seed.option[TEXT]=1;seed.option[ACCENT]=7;
    seed.elapsedHours=2;seed.minutes=36;jiffies=5183970UL;
    if(event(DOSINIT)||event(DOSPROMPT))return 1;
    for(i=0;i<40;++i) {
        if(row[i]!=cells[i])return 10+i;
        if(i && i!=39 && colors[i]!=palette[i])return 50+i;
    }
    seed.option[BLINK]=1;
    jiffies=29;event(DOSTIMER);
    if(seed.seconds || row[20]!=58)return 90;
    jiffies=30;event(DOSTIMER);
    if(seed.seconds!=1 || row[20]!=32)return 91;
    jiffies=90;event(DOSTIMER);
    if(row[20]!=58 || seed.seconds!=2)return 92;
    jiffies=17970;
    if(event(DOSTIMER)!=DOSREQUESTIO || seed.minutes!=41 || now.minute!=44 || reads)return 93;
    fail=1;event(DOSFILEIO);
    if(reads!=1 || pending || now.minute!=44 || row[20]!=46)return 94;
    rtc.year=2024;rtc.month=2;rtc.day=28;rtc.hour=23;rtc.minute=59;rtc.second=59;
    fail=0;locale.order=0;locale.hours=0;event(DOSFILEIO);
    if(row[23]!=16 || seed.elapsedHours!=2 || seed.minutes!=41)return 95;
    jiffies+=60;event(DOSTIMER);
    if(now.day!=29 || row[23]!=1 || row[18]!=49 || row[19]!=50 || row[1]!=84)return 96;
    now.year=2100;now.day=28;now.hour=23;now.minute=59;now.second=59;
    jiffies+=60;event(DOSTIMER);
    if(now.day!=1 || now.month!=3)return 97;
    now.year=2026;now.month=12;now.day=31;now.hour=23;now.minute=59;now.second=59;
    locale.order=2;seed.elapsedHours=999;seed.minutes=59;seed.seconds=59;event(DOSPROMPT);
    if(row[32]!=57 || row[33]!=57 || row[34]!=57 || row[25]!=85)return 98;
    jiffies+=60;event(DOSTIMER);
    if(seed.elapsedHours || seed.minutes || seed.seconds || now.year!=2027 || now.day!=1 || now.month!=1 ||
        row[1]!=70 || row[8]!=55 || row[27]!=85 || row[34]!=48)return 99;
    jiffies+=2159400UL;event(DOSPROMPT);
    if(seed.elapsedHours!=9 || seed.minutes!=59 || seed.seconds!=50)return 100;
    jiffies+=600UL;event(DOSPROMPT);
    if(seed.elapsedHours!=10 || seed.minutes || row[26]!=85 || row[33]!=49 || row[34]!=48)return 101;
    Byte values[3]={255,255,255};
    if(option("/TeXt:15",values) || values[TEXT]!=15 ||
       option("/accent:0",values) || values[ACCENT] ||
       option("/blink:1",values) || values[BLINK]!=1)return 102;
    if(option("/text:0",values)!=DOSBADARGS || option("/Q",values)!=DOSTERMINATE ||
       option("/quit",values)!=DOSTERMINATE || option("/?",values)!=DOSPASSTHROUGH)return 103;
    values[TEXT]=values[BLINK]=UNCHANGED;
    if(option("/text:16",values)!=DOSBADARGS || option("/test:1",values)!=DOSBADARGS ||
       option("/blink:01",values)!=DOSBADARGS || option("/qu",values)!=DOSBADARGS ||
       option("/q:",values)!=DOSBADARGS || option("",values)!=DOSBADARGS)return 104;
    return 0;
}
`);
require('child_process').execFileSync(tool('oscar64','oscar64'),['-n','-Os','-psci','-i=sdk/oscar64','-e','-o=build/test-clock.prg',file],{stdio:'inherit',windowsHide:true});
console.log('PASS CLOCK Petmate layout, blink, midnight, resync, 12-hour suffix, leap dates and uptime widths');
