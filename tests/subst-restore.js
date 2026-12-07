// Saved aliases are checked before device indexing or dereferencing their prefix.
require('./setup');
const fs=require('fs'),{functions}=require('./source');
fs.writeFileSync('build/test-subst-restore.c',`
#include <string.h>
#define SUBST_COUNT 5
#define PATHSIZE 128
typedef struct Substitution {unsigned char dev,target,length;} Substitution;
static Substitution substitutions[SUBST_COUNT];
static char working[24][128];
static unsigned char invalid_index;
static unsigned char location_index(unsigned char dev){if(dev<8||dev>30){++invalid_index;return 0;}return dev-7;}
${functions('subst_state_valid')}
static void reset(void){memset(substitutions,0,sizeof(substitutions));memset(working,0,sizeof(working));invalid_index=0;}
int main(void){
    unsigned char i;
    reset();if(!subst_state_valid())return 1;
    substitutions[0].dev=11;substitutions[0].target=0;
    if(!subst_state_valid())return 2;
    substitutions[0].target=8;strcpy(working[4],"SUB");
    if(!subst_state_valid())return 3; /* A root alias may have a nonempty cwd. */
    strcpy(working[4],"GAMES\\\\SUB");substitutions[0].length=5;
    if(!subst_state_valid())return 4;
    for(i=0;i<32;++i){
        substitutions[0].target=i;
        if(subst_state_valid()!=(i==0||(i>=8&&i<=30&&i!=11)))return 5;
    }
    substitutions[0].target=255;if(subst_state_valid())return 6;
    substitutions[0].target=8;
    for(i=1;i<8;++i){substitutions[0].dev=i;if(subst_state_valid()||invalid_index)return 7;}
    substitutions[0].dev=255;if(subst_state_valid()||invalid_index)return 8;
    substitutions[0].dev=11;substitutions[1]=substitutions[0];if(subst_state_valid())return 9;
    substitutions[1].dev=0;substitutions[1].target=255;substitutions[1].length=255;
    if(!subst_state_valid())return 10; /* Unused records retain old bytes. */
    substitutions[0].length=128;if(subst_state_valid())return 11;
    substitutions[0].length=255;if(subst_state_valid())return 12;
    substitutions[0].length=10;if(subst_state_valid())return 13;
    substitutions[0].length=4;if(subst_state_valid())return 14;
    memset(working[4],'X',127);working[4][127]=0;substitutions[0].length=127;
    if(!subst_state_valid()||invalid_index)return 15;
    return 0;
}
`);
require('./simulator')('build/test-subst-restore.c',{subst:true});
console.log('PASS restored SUBST bounds, cartridge targets, duplicate/self aliases and prefix boundaries');
