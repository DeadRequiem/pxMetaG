#ifndef PAD_H
#define PAD_H

// pads[0-1]: the two controllers as the game uses them; pads[2-3]: the same before config/filters.
typedef struct {
    unsigned short status;              // held
    unsigned short press;               // this frame
    unsigned short release;             // this frame
    unsigned short quick;               // pressed again within 6 frames
    short dir;                          // 0-4095, -1 none
    short analog;                       // > 0 for an analog pad
    int raw;                            // stick bytes as read
} pad_state;

extern pad_state pads[4];
extern int pad_mask;

void pad_init(void);
void pad_read(void);
void pad_set_angle(int angle);
int pad_get_angle(void);
int pad_dir_of(unsigned int buttons);

#endif
