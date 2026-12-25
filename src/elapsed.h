/* Shared by the UPTIME command and the CLOCK installer. Subtract civil dates separately
 * from the time of day so a long interval cannot overflow a seconds count. */
typedef struct Elapsed {
    unsigned char hour, minute, second;
} Elapsed;

/* CLOCK displays hours modulo 1000. Removing 125 days (3000 hours)
 * at a time keeps its intermediate count within a 16-bit word. */
#ifdef CLOCK_WRAP
typedef int DayCount;
#else
typedef long DayCount;
#endif

static DayCount elapsed(const DateTime *from,const DateTime *to,Elapsed *out)
{
    static const unsigned char lengths[]={31,28,31,30,31,30,31,31,30,31,30,31};
    unsigned int year=from->year;
    unsigned char month=from->month;
    int s=(int)to->second-from->second;
    int m=(int)to->minute-from->minute;
    int h=(int)to->hour-from->hour;
    /* Keep the accumulator nonnegative until both dates share a month.
     * Oscar64 1.32 can miscompile widening a negative day difference. */
    DayCount days=to->day;
    while (year<to->year || (year==to->year && month<to->month)) {
        days+=lengths[month-1];
        /* DOS supports 1900..2155, including leap year 2000. */
        if (month==2 && !(year&3) && year!=1900 && year!=2100) ++days;
        if (++month==13) { month=1; ++year; }
#ifdef CLOCK_WRAP
        if (days>=250) days-=125;
#endif
    }
    if (year!=to->year || month!=to->month || days<from->day) return -1;
    days-=from->day;
    if (s<0) { s+=60; --m; }
    if (m<0) { m+=60; --h; }
    if (h<0) { h+=24; --days; }
    out->second=s;
    out->minute=m;
    out->hour=h;
    return days;
}
