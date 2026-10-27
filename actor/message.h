#ifndef MESSAGE_H
#define MESSAGE_H

typedef struct {
    unsigned short address;             // receiver's name code
    unsigned short count;               // size of this address's group (set by message_send)
    unsigned short data[7];
    unsigned short n;                   // data words used
} message;

void message_init(void);
void message_swap(void);
int message_send(message *msg);
int message_receive(int address, message **out);

#endif
