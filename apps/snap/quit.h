/* PETSCII case differs by bit 7. Keep bare Q and QUIT for older batches. */
static unsigned char quit_option(const char *p)
{
    if (*p=='/') ++p;
    return (p[0]&127)=='q' && (!p[1] || ((p[1]&127)=='u' &&
        (p[2]&127)=='i' && (p[3]&127)=='t' && !p[4]));
}
