// Run the built-in and CLOCK variants with Oscar64, including calendar boundaries.
const fs=require('fs'),{tool}=require('./setup');
const cases=[
    ['2024-02-28T23:55:50','2024-03-01T01:00:15'],
    ['1900-02-28T12:00:00','1900-03-01T12:00:00'],
    ['2000-02-28T12:00:00','2000-03-01T12:00:00'],
    ['2100-02-28T12:00:00','2100-03-01T12:00:00'],
    ['2026-12-31T23:59:59','2027-01-01T00:00:00'],
    ['2026-06-01T12:00:00','2026-06-01T12:00:00'],
    ['2026-06-01T12:00:00','2026-06-01T11:59:59'],
    ['2026-06-01T12:00:00','2026-05-31T23:59:59'],
    ['1900-01-01T00:00:00','2155-12-31T23:59:59'],
    ['2025-01-01T00:00:00','2025-02-11T16:00:00']
];
const record=s=>'{'+s.split(/[-T:]/).map(Number).join(',')+'}';
for(const wrap of [false,true]) {
    const rows=cases.map(([a,b])=>{
        const sec=(Date.parse(b+'Z')-Date.parse(a+'Z'))/1000;
        return '{'+record(a)+','+record(b)+','+[
            sec<0?-1:Math.floor(sec/(wrap?3600:86400))%(wrap?1000:100000),
            Math.floor(sec/3600)%24,Math.floor(sec/60)%60,sec%60
        ].join(',')+'}';
    });
    const file='build/test-uptime'+Number(wrap);
    fs.writeFileSync(file+'.c',`
#include "../src/datetime.h"
${wrap?'#define CLOCK_WRAP':''}
#include "../src/elapsed.h"
static const struct Case {
    DateTime a,b;
    long count;
    int h,m,s;
} cases[]={${rows.join(',')}};
int main(void) {
    unsigned char i;
    for (i=0;i<${rows.length};i++) {
        const struct Case *c=cases+i;
        Elapsed age;
        DayCount days=elapsed(&c->a,&c->b,&age);
        if (days<0) {
            if(c->count>=0)return i+1;
            continue;
        }
#ifdef CLOCK_WRAP
        days=(days*24+age.hour)%1000;
#endif
        if (days!=c->count || age.hour!=c->h || age.minute!=c->m || age.second!=c->s) return i+1;
    }
    return 0;
}
`);
    require('child_process').execFileSync(tool('oscar64','oscar64'),['-n','-Os','-psci','-e','-o='+file+'.prg',file+'.c'],{stdio:'inherit',windowsHide:true});
}
console.log('PASS UPTIME and CLOCK calendar arithmetic, leap centuries, backwards times and wrap');
