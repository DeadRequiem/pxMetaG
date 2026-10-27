// Memory cards (card.c): each port's state and directory, and reading, writing, deleting and formatting files.
// Results are card_code's: 0 done, 0x01000000 a new card, 0x80000000 and up an error.
#ifndef CARD_H
#define CARD_H

typedef struct {
    char name[20];
    unsigned char flag;
    int size;                           // bytes
} card_file;

typedef struct {
    unsigned char port;
    unsigned char state;                // 1 ready, 2 to check, 3 to check once, 4 a new card, 5 not formatted or not
                                        // usable yet (checked again from the start)
    unsigned char n_files;
    unsigned char free;                 // blocks free of 15
    card_file files[15];
} card_port;

extern int card_started;
extern long card_ev_hw_ioe;
extern long card_ev_hw_error;
extern long card_ev_hw_timeout;
extern long card_ev_hw_new;
extern long card_ev_sw_ioe;
extern long card_ev_sw_error;
extern long card_ev_sw_timeout;
extern long card_ev_sw_new;
extern void (*card_hw_handler)(int result);
extern void (*card_sw_handler)(int result);
extern volatile int card_sw_result;
extern volatile int card_hw_result;
extern card_port card_ports[2];
extern volatile int card_transfer;

void card_hw_done(int result);
void card_sw_done(int result);
void card_hw_ioe(void);
void card_hw_error(void);
void card_hw_timeout(void);
void card_hw_new(void);
void card_sw_ioe(void);
void card_sw_error(void);
void card_sw_timeout(void);
void card_sw_new(void);
void card_idle(void);
int easy_format_test(int chan);
int load_dir(int port, int *blocks);
void card_load_dir(int port);
unsigned int card_code(int result);
void card_reset_ports(void);
unsigned int card_check(int port);
void card_start(void);
void card_stop(void);
unsigned int card_info(int port);
card_port *card_get_port(int port);
int card_delete(int port, char *name);
void card_hw_transfer(int result);
void card_sw_transfer(int result);
void card_transfer_start(int size);
void card_write(int port, char *name, int offset, void *buf, int size);
void card_read(int port, char *name, int offset, void *buf, int size);
int card_transfer_left(void);
int card_format(int port);

#endif
