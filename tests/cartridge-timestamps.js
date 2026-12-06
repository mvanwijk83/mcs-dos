// Production mailbox adapters with a controlled configured-clock response.
require('./setup');
const fs = require('fs'), {functions} = require('./source');
fs.writeFileSync('build/test-cartridge-timestamps.c', `
#include <string.h>
#include "../src/datetime.h"
#include "../src/cart-protocol.h"
#undef CART_MAILBOX
#undef CART_TEXT
static unsigned char mailbox[128];
#define CART_MAILBOX mailbox
#define CART_TEXT ((char *)(mailbox+8))
static unsigned char reads,sets,available=1;
static unsigned char stamp[7];
static unsigned char clock_snapshot(DateTime *dt){
    ++reads;dt->year=2026;dt->month=12;dt->day=3;
    dt->hour=21;dt->minute=42;dt->second=59;return available;
}
static void call(unsigned char op,unsigned char f){
    mailbox[4]=0;
    if(op==CART_TIME){memcpy(stamp,CART_TEXT,7);++sets;}
    if(op==CART_LOOKUP)memcpy(CART_TEXT+32,stamp,7);
}
${functions('packtime','cart_gettime','cart_settime','cart_touch')}
int main(void){
    DateTime dt;
    cart_touch(3);
    if(reads!=1||sets!=1||stamp[0]!=234||stamp[1]!=7||stamp[6]!=59)return 2;
    if(!cart_gettime("file",&dt)||dt.year!=2026||dt.month!=12||dt.minute!=42)return 3;
    available=0;cart_touch(3);
    if(reads!=2||sets!=2||cart_gettime("file",&dt)||dt.year)return 4;
    /* A copy from an undated drive overrides an available clock. */
    available=1;memset(&dt,0,sizeof(dt));cart_settime(3,&dt);
    if(reads!=2||sets!=3||stamp[0]||stamp[1])return 5;
    /* A dated copy preserves the original, including seconds. */
    dt.year=1999;dt.month=1;dt.day=2;dt.second=13;
    cart_settime(3,&dt);
    if(reads!=2||sets!=4||!cart_gettime("file",&dt)||dt.year!=1999||dt.second!=13)return 6;
    return 0;
}
`);
require('./simulator')('build/test-cartridge-timestamps.c', {regional: true});
console.log('PASS cartridge clock timestamps, unavailable clocks, dated copies and undated copies');
