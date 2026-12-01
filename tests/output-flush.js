require('./setup');
const fs=require('fs'),{functions}=require('./source');
fs.writeFileSync('build/test-output-flush.c',`
#include <stdio.h>
#include <string.h>
#undef mount_guard
#define OUTPUT_FILE 1
#define OUTPUT_CHANNEL 5
static unsigned char outputkind=OUTPUT_FILE;
typedef struct Path {unsigned char dev;char name[17],dir[128];} Path;
static Path outputpath={11,"MCSNOPT","TEMP"};
static char fmtbuf[160],outputbuf[128];
#define diskcmd fmtbuf
static unsigned char outputused=128,outputmode='w',outputstarted;
static int response=-2;
static unsigned char mount_guard(const Path *p){return 1;}
static unsigned char location_file(unsigned char d,const char *p){return 1;}
static int channel_open(unsigned char a,unsigned char d,unsigned char s,const char *c){return strcmp(c,"0:MCSNOPT,s,w") && strcmp(c,"0:MCSNOPT,s,a");}
static int diskstatus(unsigned char d,unsigned char r){return 0;}
static void channel_close(unsigned char a){}
static int channel_write(unsigned char a,const void *b,unsigned int n){return response==-2 ? n : response;}
${functions('output_append')}
int main(void){strcpy(fmtbuf,"  2 File(s)       349,696 bytes");if(!output_append()||strcmp(fmtbuf,"  2 File(s)       349,696 bytes"))return 1;response=127;if(output_append())return 2;response=0;if(output_append())return 3;response=-1;if(output_append())return 4;response=-2;if(!output_append())return 5;if(strcmp(fmtbuf,"  2 File(s)       349,696 bytes"))return 6;puts("PASS output flush formatting, success, short write, zero write and write error");return 0;}
`);
require('./simulator')('build/test-output-flush.c');
