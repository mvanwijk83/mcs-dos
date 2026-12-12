/* Nibbles for MCS-DOS. Single-player adaptation of NIBBLES.BAS,
 * QBasic Nibbles, Copyright (C) Microsoft Corporation 1990.
 * The supplied BASIC source uses one-based coordinates. Here x=0..39,
 * y=0..24, with row 0 reserved for the score line. */
#include <mcsdos.h>
#include <stdlib.h>
#include <string.h>

typedef unsigned char byte;
typedef unsigned int word;
#define REG(a) (*(volatile byte *)(a))
#define SCREEN ((byte *)0xe000)
#define COLOR ((byte *)0xd800)
#define FONT ((byte *)0xeb80)
#define CLOCK REG(0xa2)
#define SID ((volatile byte *)0xd400)
#define WALL 1
#define SNAKE 2
#define UP 0
#define DOWN 1
#define LEFT 2
#define RIGHT 3

static byte board[1000], oldfont[192], pointers[6], saved[47];
static byte mono, faster, skill, previous, lastJoy, shift;
static byte x, y, direction, lives, digit, level, length, head, growing;
static byte xs[256], ys[256];
static int score;
static word target, seed;
static char digits[8];

/* Original PLAY sequences at T160. Note 0 is silence, the octave groups
 * start on QBasic C0, C1 and C2. Durations are in eighths of a jiffy. */
static const byte theme[] = {6,7,8,7,6,7,8,6,6,0};
static const byte eaten[] = {6,6,6,8,0};
static const byte died[] = {3,4,5,3,4,2,1,0};
static const word pitch[] = {
    0,557,626,702,743,834,1114,1253,1403,1485,1669,
    0,537,604,676,716,803,1073,1205,1352,1431,1607
};
static const byte *song;
static byte note, octave, duration;
static int remain;

static void play(const byte *tune, byte ticks, byte high)
{
    song = tune;
    duration = ticks;
    octave = high;
    note = remain = 0;
}

static void tick(void)
{
    while (CLOCK == previous) {}
    previous = CLOCK;
    if (!song) return;
    if (remain <= 0) {
        byte n = song[note];
        SID[4] = 0x40;
        if (!n) { song = (const byte *)0; return; }
        word hz = pitch[n + (REG(0x2a6) ? 0 : 11)] << octave;
        SID[0] = hz;
        SID[1] = hz >> 8;
        SID[4] = 0x41;
        remain += duration;
        if (note++ >= 6 && song == theme) remain += duration;
    }
    remain -= 8;
    if (remain <= 8) SID[4] = 0x40;
}

/* KERNAL hides the screen and font on reads. Save the original glyphs
 * with interrupts masked. Ordinary writes reach RAM through ROM. */
static void video(void)
{
    shift = REG(0x291);
    REG(0x291) = 128;
    for (byte i=0; i<47; i++)
        if (i<17 || i==21 || i==22 || i==23 || (i>=27 && i<=29) || i>=32)
            saved[i] = REG(0xd000+i);
    REG(0xd015) = 0;
    __asm {
        php
        sei
        lda #$34
        sta 1
        ldx #5
    stash:
        lda $e3f8,x
        sta pointers,x
        dex
        bpl stash
        ldx #0
    copy:
        lda $eb80,x
        sta oldfont,x
        inx
        cpx #192
        bne copy
        lda #$36
        sta 1
        plp
    }
    /* Decorative dialog edges and a 24 x 16 background sprite.
     * The playfield itself uses only spaces and reverse spaces. */
    memset(FONT+24,255,4);
    memset(FONT+28,0,4);
    memset(FONT+56,0,4);
    memset(FONT+60,255,4);
    memset(FONT+128,255,48);
    memset(FONT+176,0,16);
    REG(0xd020) = 0;
    REG(0xd021) = 0;
    SID[24] = 15;
    SID[2] = 0;
    SID[5] = 0;
    SID[3] = 8;
    SID[6] = 0xf0;
}

static void clear(void)
{
    memset(SCREEN, 32, 1000);
    memset(COLOR, 1, 1000);
}

static void leave(void)
{
    REG(0xd015) = 0;
    SID[4] = 0;
    SID[24] = 0;
    clear();
    memcpy(FONT, oldfont, sizeof(oldfont));
    memcpy(SCREEN+1016,pointers,6);
    for (byte i=0; i<47; i++)
        if (i<17 || i==22 || i==23 || (i>=27 && i<=29) || i>=32)
            REG(0xd000+i) = saved[i];
    REG(0xd015) = saved[21];
    REG(0x291) = shift;
    memset(COLOR,REG(0x286),1000);
    REG(0xc6) = 0;
    mcs_exit(0);
}

static void text(word at, const char *s, byte ink)
{
    while (*s) {
        byte c = *s++;
        SCREEN[at] = c >= 193 ? c - 128 : c >= 64 ? c - 64 : c;
        COLOR[at++] = ink;
    }
}

static void center(byte row, const char *s)
{
    text(row * 40 + (40 - strlen(s)) / 2, s, 1);
}

/* CIA1 port A is shared with the keyboard. Discard phantom key events
 * while the stick is active. Fire is edge-triggered across dialogs. */
static byte key(void)
{
    tick();
    byte j = ~REG(0xdc00) & 31;
    byte pressed = j & ~lastJoy;
    lastJoy = j;
    if (j) {
        REG(0xc6) = 0;
        if (pressed & 16) return ' ';
        if (pressed & 1) return 'w';
        if (pressed & 2) return 's';
        if (pressed & 4) return 'a';
        if (pressed & 8) return 'd';
        return 0;
    }
    byte c = __asm { jsr $ffe4; sta accu };
    c &= 127;
    if (c == 3 || c == 'q') leave();
    return c;
}

static byte waitkey(void)
{
    byte c;
    do { c = key(); } while (!c);
    return c;
}

static void intro(void)
{
    clear();
    center(3,"N i b b l e s   6 4");
    center(5,"Original by Microsoft Corp., (C)1990");
    center(6,"MCS-DOS port by MCS Labs, 2026");
    center(8,"Navigate Sammy around the game board");
    center(9,"trying to eat up numbers while");
    center(10,"avoiding running into walls.");
    center(12,"Game Controls");
    text(567,"W",7);
    text(605,"A   D     Joystick in port 2",7);
    text(647,"S",7);
    center(18,"P - Pause       Q - Quit");
    center(23,"Press any key or fire to continue");
    play(theme,90,0);
    byte phase = 0;
    for (;;) {
        byte n = phase;
        word p = 0;
        for (byte i = 0; i < 60; i++) {
            SCREEN[p] = SCREEN[879-p] = n ? 32 : 42;
            COLOR[p] = COLOR[879-p] = 2;
            p += i < 39 ? 1 : 40;
            if (++n == 5) n = 0;
        }
        if (++phase == 5) phase = 0;
        for (byte i=0; i<4; i++) if (key()) goto setup;
    }
setup:
    clear();
    center(3,"Skill level (1 to 100)");
    text(246,"  1 = Novice",15);
    text(286," 90 = Expert",15);
    text(326,"100 = Twiddle Fingers",15);
    center(11,"Type a number or use left / right");
    center(12,"Return or fire to accept");
    skill = 40;
    byte typed = 0;
    for (;;) {
        itoa(skill,digits,10);
        text(178,"   ",1);
        text(178,digits,7);
        byte c = waitkey();
        if (c == ' ' || c == 13) { if (skill) break; }
        else if (c == 20) skill /= 10;
        else if (c >= '0' && c <= '9') {
            if (!typed || skill >= 10 && (skill != 10 || c != '0')) skill = 0;
            skill = skill * 10 + c - '0';
            typed = 1;
        } else if (c == 'a' && skill > 1) --skill;
        else if (c == 'd' && skill < 100) ++skill;
    }
    center(15,"Increase speed during play? (Y/N)");
    center(16,"Left = Yes     Fire = No");
    byte c;
    do { c = waitkey(); } while (c != 'y' && c != 'a' && c != 'n' && c != ' ' && c != 13);
    faster = c == 'y' || c == 'a';
    center(18,"Monochrome or color monitor? (M/C)");
    center(19,"Left = Mono   Fire = Color");
    do { c = waitkey(); } while (c != 'm' && c != 'a' && c != 'c' && c != ' ' && c != 13);
    mono = c == 'm' || c == 'a';
    REG(0xd016) = saved[22] & 0xef;
    REG(0xd021) = REG(0xd020) = mono ? 0 : 6;
    seed = (REG(0xdc04) << 8) | CLOCK | 1;
}

static word cell(byte col, byte row)
{
    return row * 40 + col;
}

static void draw(word p)
{
    SCREEN[p] = board[p] ? 160 : 32;
    COLOR[p] = board[p] == WALL ? (mono ? 12 : 10) : (mono ? 1 : 7);
    if (p == target) SCREEN[p] = 48 + digit;
}

static void put(byte col, byte row, byte val)
{
    word p = cell(col,row);
    board[p] = val;
    draw(p);
}

static void wall(byte col, byte top, byte bottom)
{
    for (; top <= bottom; top++) put(col,top,WALL);
}

static void bar(byte row, byte left, byte right)
{
    for (; left <= right; left++) put(left,row,WALL);
}

static void arena(void)
{
    target = 0;
    clear();
    memset(board,0,sizeof(board));
    bar(1,0,39);
    bar(24,0,39);
    wall(0,2,23);
    wall(39,2,23);
    x = 32; y = 3; direction = DOWN;
    switch (level) {
    case 1:
        x = 24; y = 12; direction = RIGHT;
        break;
    case 2:
        bar(12,9,29);
        x = 29; direction = LEFT;
        break;
    case 3:
        wall(9,5,19); wall(29,5,19);
        x = 24; y = 12; direction = UP;
        break;
    case 4:
        wall(9,2,14); wall(30,11,23);
        bar(18,1,19); bar(7,20,38);
        x = 29; direction = LEFT;
        break;
    case 5:
        // Leave an entrance at each corner of the inner box.
        wall(10,7,18); wall(29,7,18);
        bar(5,11,28); bar(20,11,28);
        x = 24; y = 12; direction = UP;
        break;
    case 6:
        for (byte i=4; i<39; i+=5) { wall(i,2,10); wall(i,15,23); }
        break;
    case 7:
        for (byte i=2; i<=23; i+=2) put(19,i,WALL);
        break;
    case 8:
        for (byte i=4; i<39; i+=5) {
            if (i & 1) wall(i,6,23);
            else wall(i,2,19);
        }
        break;
    case 9:
        for (byte i=3; i<=22; i++) {
            put(i,i,WALL); put(i+14,i,WALL);
        }
        x = 37; y = 19; direction = UP;
        break;
    default:
        for (byte i=4; i<39; i+=5)
            for (byte r=2+(i&1); r<=23; r+=2) put(i,r,WALL);
    }
    digit = 1;
    length = growing = head = 0;
}

static void hud(void)
{
    memset(SCREEN,32,40);
    text(0,"SAMMY-->  Lives: ",1);
    SCREEN[17] = 48+lives;
    text(21,"Level",1);
    itoa(level,digits,10);
    text(27,digits,1);
    itoa(score,digits,10);
    if (score >= 0 && score < 10) SCREEN[38] = 48;
    text(40-strlen(digits),digits,1);
}

static byte dialog(const char *msg, byte over)
{
    word start = over ? 363 : 403;
    word end = over ? 557 : 517;
    /* Six expanded sprites behind the text supply a local background.
     * The last sprite overlaps its neighbour to finish at column 35. */
    for (byte i=0; i<6; i++) {
        SCREEN[1016+i] = 176;
        REG(0xd000+2*i) = i==5 ? 8 : 56+48*i;
        REG(0xd001+2*i) = over ? 126 : 134;
        REG(0xd027+i) = mono ? 0 : 2;
    }
    REG(0xd010) = 32;
    REG(0xd01c) = 0;
    REG(0xd01d) = REG(0xd01b) = 63;
    REG(0xd017) = over ? 63 : 0;
    for (word p=start; p<end; p+=40) {
        memset(SCREEN+p+1,p==start ? 115 : p+40>=end ? 119 : 32,32);
        SCREEN[p] = SCREEN[p+33] = 160;
        memset(COLOR+p,1,34);
    }
    REG(0xd015) = 63;
    if (over) {
        center(10,"G A M E   O V E R");
        center(12,msg);
    } else center(11,msg);
    byte c;
    do { c = waitkey(); } while (c!=' ' && (!over || (c!='y' && c!='n' && c!='a')));
    REG(0xd015) = 0;
    for (word p=start; p<end; ++p) draw(p);
    return c != 'n' && c != 'a';
}

static void number(void)
{
    do {
        seed = (seed >> 1) ^ ((seed & 1) ? 0xb400 : 0);
        target = seed & 1023;
    } while (target < 80 || target >= 960 || board[target] || target==cell(x,y));
    draw(target);
}

static void erase(void)
{
    word p = target;
    target = 0;
    draw(p);
    for (byte i=0; i<10; i++) {
        for (byte j=i; j<length; j+=10) {
            byte k = head-j;
            put(xs[k],ys[k],0);
        }
        tick();
    }
}

static __noinline byte step(void)
{
    if (direction == UP) --y;
    if (direction == DOWN) ++y;
    if (direction == LEFT) --x;
    if (direction == RIGHT) ++x;
    word p = cell(x,y);
    if (board[p]) return 0;
    if (p == target) {
        play(eaten,45,0);
        score += digit;
        growing += digit * 2;
        hud();
        if (++digit == 10) return 2;
        target = 0;
    }
    if (length < 2) ++length;
    else if (growing) { --growing; ++length; }
    else {
        byte k = head+1-length;
        put(xs[k],ys[k],0);
    }
    ++head;
    xs[head]=x; ys[head]=y;
    put(x,y,SNAKE);
    if (!target) number();
    return 1;
}

int main(void)
{
    video();
    intro();
    do {
        score = 0;
        lives = 5;
        level = 1;
        byte speed = skill, next = 1;
        while (lives) {
            arena();
            hud();
            if (next) {
                char msg[30] = "Level ";
                itoa(level,msg+6,10);
                strcat(msg,",  Push Space");
                dialog(msg,0);
            }
            play(theme,36,1);
            number();
            byte result, fraction = 0;
            do {
                byte turn = direction;
                /* Fractional jiffies let adjacent skill levels differ. */
                fraction += 116-speed;
                byte delay = fraction/8;
                fraction &= 7;
                for (byte i=0; i<delay; ++i) {
                    byte c = key();
                    if (c == 'p') dialog("Game Paused ... Push Space",0);
                    if (c=='w' && direction!=DOWN) turn=UP;
                    if (c=='s' && direction!=UP) turn=DOWN;
                    if (c=='a' && direction!=RIGHT) turn=LEFT;
                    if (c=='d' && direction!=LEFT) turn=RIGHT;
                }
                direction = turn;
                result = step();
            } while (result == 1);
            next = result == 2;
            if (!next) play(died,23,0);
            erase();
            if (next) {
                if (level < 255) ++level;
                if (faster) speed = speed > 95 ? 100 : speed+5;
            } else {
                score -= 10;
                --lives;
                hud();
                dialog("Sammy Dies! Push Space! --->",0);
            }
        }
    } while (dialog("Play Again?   (Y/N)",1));
    leave();
    return 0;
}
