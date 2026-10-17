// Memory cards through Sony's card and file calls. The eight card events call the current handler with 1 done,
// 2 an error, 3 a time-out, 4 a new card; the idle handlers keep it for the waits here.
#include "sdk.h"
#include "card.h"
#include "mts_new.h"

int card_started = 0;

long card_ev_hw_ioe;
long card_ev_hw_error;
long card_ev_hw_timeout;
long card_ev_hw_new;
long card_ev_sw_ioe;
long card_ev_sw_error;
long card_ev_sw_timeout;
long card_ev_sw_new;
void (*card_hw_handler)(int result);
void (*card_sw_handler)(int result);

// volatile: written by the event callbacks.
volatile int card_sw_result;
volatile int card_hw_result;
card_port card_ports[2];
volatile int card_transfer;             // bytes still to read or write, -1 after an error

static __inline__ void card_wait_idle(void)
{
    printf("[R]");
    while (card_hw_handler != card_hw_done || card_sw_handler != card_sw_done) {
        printf("ACCESS WAIT..\n");
        func_8008C088(2);
    }
}

void card_hw_done(int result)
{
    card_hw_result = result;
}

void card_sw_done(int result)
{
    card_sw_result = result;
}

void card_hw_ioe(void)
{
    card_hw_handler(1);
}

void card_hw_error(void)
{
    printf("*** hw card error\n");
    card_hw_handler(2);
}

void card_hw_timeout(void)
{
    printf("[C.H.T.O]");
    card_hw_handler(3);
}

void card_hw_new(void)
{
    printf("*** hw card new\n");
    card_hw_handler(4);
}

void card_sw_ioe(void)
{
    card_sw_handler(1);
}

void card_sw_error(void)
{
    printf("*** sw card error\n");
    card_sw_handler(2);
}

void card_sw_timeout(void)
{
    printf("[C.S.T.O]");
    card_sw_handler(3);
}

void card_sw_new(void)
{
    printf("*** sw card new\n");
    card_sw_handler(4);
}

void card_idle(void)
{
    card_hw_handler = card_hw_done;
    card_sw_handler = card_sw_done;
}

int easy_format_test(int chan)
{
    unsigned char buf[128];

    printf("easy_format_test\n");
    memset(buf, 0, sizeof(buf));
    card_wait_idle();
    card_hw_result = 0;
    card_sw_result = 0;
    _card_read(chan, 0, buf);
    do {
        func_8008C088(1);
    } while (!card_hw_result);
    if (card_hw_result != 1) {
        printf("card_error\n");
        return 2;
    }
    if (buf[0] == 'M' && buf[1] == 'C') {
        printf("card_normal\n");
        return 1;
    }
    printf("card_unformat\n");
    return 5;
}

int load_dir(int port, int *blocks)
{
    struct DIRENTRY dir;
    char path[32];
    int n, used;

    used = 0;
    sprintf(path, "bu%02X:*", port << 4);
    printf("load_dir %s start\n", path);
    if (firstfile(path, &dir)) {
        n = 0;
        do {
            memcpy(card_ports[port].files[n].name, dir.name, sizeof(dir.name));
            card_ports[port].files[n].flag = 0;
            card_ports[port].files[n].size = dir.size;
            used += (dir.size + 8191) / 8192;
            n++;
        } while (nextfile(&dir));
        printf("TOTAL %d FILES used %d block\n", n, used);
        *blocks = used;
        return n;
    }
    printf("NO FILE\n");
    *blocks = 0;
    return 0;
}

void card_load_dir(int port)
{
    int blocks;

    card_ports[port].port = port;
    card_ports[port].state = 1;
    card_ports[port].n_files = load_dir(port, &blocks);
    card_ports[port].free = 15 - blocks;
}

unsigned int card_code(int result)
{
    switch (result) {
    case 1:
        return 0;
    case 2:
        return 0xC0000002;
    case 3:
        return 0xC0000003;
    case 4:
        return 0x01000000;
    }
    return 0x80000000;
}

void card_reset_ports(void)
{
    card_ports[0].state = 2;
    card_ports[1].state = 2;
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
// 0 ready, 0x01000000 a new card, 0x80000001 not formatted, 0x80000002 no answer after eleven tries;
// after an error or a time-out, card_info's code.
unsigned int card_check(int port)
{
    int chan, tries, r, state;

    tries = 0;
    chan = port << 4;
    state = card_ports[port].state;
    if (state == 5 || state == 2) {
        goto new_card;
    }
info:
    card_wait_idle();
    card_hw_result = 0;
    card_sw_result = 0;
    _card_info(chan);
    if (tries++ >= 11) {
        printf("MEMCARD:RETRY OVER!!\n");
        return 0x80000002;
    }
    do {
        func_8008C088(1);
    } while (!card_sw_result);
    r = card_sw_result;
    switch (r) {
    case 1:
        if (card_ports[port].state == 5) {
            return 0x80000001;
        }
        if (card_ports[port].state == 4) {
            goto found_new;
        }
        card_ports[port].state = r;
        return 0;
    case 2:
    case 3:
        card_ports[port].state = r;
        return card_info(port);
    case 4:
        goto new_card;
    default:
        return;                         // unreachable (answers are 1 to 4); the original returns what $v0 holds (docs/open-items.md)
    }
new_card:
    card_wait_idle();
    card_hw_result = 0;
    card_sw_result = 0;
    _card_clear(chan);
    do {
        func_8008C088(1);
    } while (!card_hw_result);
    if (card_hw_result == 1) {
        card_ports[port].state = 4;
        card_wait_idle();
        card_hw_result = 0;
        card_sw_result = 0;
        _card_load(chan);
        do {
            func_8008C088(1);
        } while (!card_sw_result);
        r = card_sw_result;
        if (r == 4) {
            card_ports[port].state = 5;
            return 0x80000001;
        }
        if (r == 1) {
            card_ports[port].state = 4;
            return 0x01000000;
        }
        printf("RETRY(new)\n");
    } else {
        printf("RETRY\n");
    }
    goto info;
found_new:
    return 0x01000000;
}

void card_start(void)
{
    int port, r;

    if (card_started) {
        return;
    }
    card_started = 1;
    card_hw_result = 1;
    card_sw_result = 1;
    card_idle();
    EnterCriticalSection();
    card_ev_hw_ioe = OpenEvent(0xF0000011, 0x0004, 0x1000, (long (*)())card_hw_ioe);
    card_ev_hw_error = OpenEvent(0xF0000011, 0x8000, 0x1000, (long (*)())card_hw_error);
    card_ev_hw_timeout = OpenEvent(0xF0000011, 0x0100, 0x1000, (long (*)())card_hw_timeout);
    card_ev_hw_new = OpenEvent(0xF0000011, 0x2000, 0x1000, (long (*)())card_hw_new);
    card_ev_sw_ioe = OpenEvent(0xF4000001, 0x0004, 0x1000, (long (*)())card_sw_ioe);
    card_ev_sw_error = OpenEvent(0xF4000001, 0x8000, 0x1000, (long (*)())card_sw_error);
    card_ev_sw_timeout = OpenEvent(0xF4000001, 0x0100, 0x1000, (long (*)())card_sw_timeout);
    card_ev_sw_new = OpenEvent(0xF4000001, 0x2000, 0x1000, (long (*)())card_sw_new);
    EnableEvent(card_ev_hw_ioe);
    EnableEvent(card_ev_hw_error);
    EnableEvent(card_ev_hw_timeout);
    EnableEvent(card_ev_hw_new);
    EnableEvent(card_ev_sw_ioe);
    EnableEvent(card_ev_sw_error);
    EnableEvent(card_ev_sw_timeout);
    EnableEvent(card_ev_sw_new);
    ExitCriticalSection();
    InitCARD(0);
    StartCARD();
    _bu_init();
    func_8008BD4C();
    card_reset_ports();
    for (port = 0; port < 2; port++) {
        if (card_check(port) == 0) {
            r = easy_format_test(port);
            if (r == 5) {
                card_ports[port].state = 5;
            } else if (r == 1) {
                card_ports[port].state = 1;
            } else {
                card_ports[port].state = 2;
            }
        } else {
            card_ports[port].state = 5; // any other answer, also a present card's 0x01000000 at a cold start
        }
    }
}

void card_stop(void)
{
    StopCARD();
    EnterCriticalSection();
    CloseEvent(card_ev_hw_ioe);
    CloseEvent(card_ev_hw_error);
    CloseEvent(card_ev_hw_timeout);
    CloseEvent(card_ev_hw_new);
    CloseEvent(card_ev_sw_ioe);
    CloseEvent(card_ev_sw_error);
    CloseEvent(card_ev_sw_timeout);
    CloseEvent(card_ev_sw_new);
    ExitCriticalSection();
    card_started = 0;
}

// Other states leave tries unset (docs/open-items.md).
unsigned int card_info(int port)
{
    int tries, i, r;

    switch (card_ports[port].state) {
    case 1:
    case 4:
        return card_code(card_ports[port].state);
    case 3:
        tries = 1;
        break;
    case 2:
        tries = 20;
        break;
    }
    for (i = 0; i < tries; i++) {
        card_wait_idle();
        card_hw_result = 0;
        card_sw_result = 0;
        _card_info(port << 4);
        do {
            func_8008C088(1);
        } while (!card_sw_result);
        r = card_sw_result;
        if (r == 1 || r == 4) {
            return card_code(r);
        }
        func_8008C088(3);
    }
    return card_code(r);
}

card_port *card_get_port(int port)
{
    if (card_ports[port].state == 1 || card_ports[port].state == 4) {
        card_load_dir(port);
        card_ports[port].state = 1;
        return &card_ports[port];
    }
    return 0;
}

int card_delete(int port, char *name)
{
    char path[32];

    if (card_ports[port].state == 1) {
        sprintf(path, "bu%02X:%s", port << 4, name);
        if (erase(path)) {
            printf("Deleted File %s", name);
            return 1;
        }
        printf("ERROR : can't delete %s\n", name);
    }
    return 0;
}

void card_hw_transfer(int result)
{
    if (result == 1) {
        card_transfer -= 128;
        if (card_transfer == 0) {
            card_hw_handler = card_hw_done;
        }
    } else {
        card_transfer = -1;
        card_idle();
    }
}

void card_sw_transfer(int result)
{
    if (result == 1) {
        printf("MEMCARD READ/WRITE end\n");
    } else {
        printf("ERROR : MEMCARD READ/WRITE\n");
    }
    card_sw_handler = card_sw_done;
}

void card_transfer_start(int size)
{
    card_hw_handler = card_hw_transfer;
    card_sw_handler = card_sw_transfer;
    card_transfer = size;
}

void card_write(int port, char *name, int offset, void *buf, int size)
{
    char path[32];
    int fd, blocks;

    blocks = (size + 8191) / 8192;
    sprintf(path, "bu%02X:%s", port << 4, name);
    fd = open(path, blocks << 16 | 0x200); // create, with that many blocks
    if (fd < 0) {
        printf("Warning : MEMCARD create error ... overwrite\n");
    }
    close(fd);
    fd = open(path, 0x8002);            // write, without waiting
    if (fd < 0) {
        printf("MEMCARD WRITE ERROR FD %d\n", fd);
        card_transfer = -1;
        return;
    }
    printf("MEMCARD WRITE %s FD %d SIZE %d\n", name, fd, size);
    size = (size + 127) / 128 * 128;
    if (offset > 0) {
        lseek(fd, offset, 0);
    }
    card_transfer_start(size);
    write(fd, buf, size);
    close(fd);
    printf("WRITING FILE %s...\n", name);
}

void card_read(int port, char *name, int offset, void *buf, int size)
{
    char path[32];
    int fd;

    sprintf(path, "bu%02x:%s", port << 4, name);
    fd = open(path, 0x8001);            // read, without waiting
    if (fd < 0) {
        printf("MEMCARD READ ERROR FD %d\n", fd);
        card_transfer = -1;
        return;
    }
    size = (size + 127) / 128 * 128;
    printf("MEMCARD READ %s FD %d SIZE %d\n", name, fd, size);
    if (offset > 0) {
        lseek(fd, offset, 0);
    }
    card_transfer_start(size);
    read(fd, buf, size);
    close(fd);
    printf("READING FILE %s...\n", name);
}

int card_transfer_left(void)
{
    return card_transfer;
}

int card_format(int port)
{
    char path[32];
    int tries;

    tries = 4;
    sprintf(path, "bu%02x:", port << 4);
    if (card_ports[port].state == 5) {
    again:
        if (format(path)) {
            printf("FORMATED %d\n", port);
            card_ports[port].state = 1;
            return 1;
        }
        if (--tries > 0) {
            goto again;
        }
        printf("ERROR : MEMCARD FORMAT\n");
        return 0;
    }
    printf("ERROR : MEMCARD FORMATED CARD\n");
    return 0;
}
