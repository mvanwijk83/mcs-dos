/* OPTEST exercises one exact-name operation at a time. No implicit
 * replacement or wildcard expansion. STAMP sets a fixed test date. */
#include <mcsdos.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>

static char op[10], first[DOSPATHSIZE], second[DOSPATHSIZE], digits[6];
static DosDateTime stamp = {2024,2,29,12,34,56};

int main(void)
{
    unsigned char n = dosgetargc(), r;
    unsigned int size = 0;
    if (n<3 || n>4 || dosgetarg(1,op,sizeof(op)) ||
        dosgetarg(2,first,sizeof(first)) ||
        (n==4 && dosgetarg(3,second,sizeof(second)))) goto usage;
    for (char *p=op; *p; ++p) *p=tolower(*p);
    if (!strcmp(op,"md")) {
        if (n==4) {
            if (!second[0] || strlen(second)>4) goto usage;
            for (char *p=second; *p; ++p) {
                if (*p<'0' || *p>'9') goto usage;
                size=size*10+*p-'0';
            }
        }
        r=dosmkdir(first,size);
    } else if (n==4) {
        if (!strcmp(op,"copy")) r=dosfcopy(first,second,DOSCREATE);
        else if (!strcmp(op,"ren")) r=dosfrename(first,second);
        else goto usage;
    } else if (!strcmp(op,"del")) r=dosfdelete(first);
    else if (!strcmp(op,"rd")) r=dosrmdir(first);
    else if (!strcmp(op,"lock")) r=dosfsetattr(first,1);
    else if (!strcmp(op,"unlock")) r=dosfsetattr(first,0);
    else if (!strcmp(op,"stamp")) r=dosfsettime(first,&stamp);
    else goto usage;
    if (r) {
        utoa(r,digits,10);
        doswrite("DOS "); doswrite(digits); dosnewline();
        dosprintfileerror();
    } else doswrite("OPTEST OK\n");
    return r;
usage:
    doswrite("OPTEST copy|ren source destination\n"
             "OPTEST lock|unlock|stamp|del file\n"
             "OPTEST md directory [1581 sectors]\n"
             "OPTEST rd directory\n"
             "STAMP sets 2024-02-29 12:34:56\n"
             "No prompts. Use test files only.\n");
    return 1;
}
