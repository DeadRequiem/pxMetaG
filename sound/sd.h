// sd.c: the sound driver. sd_set's codes by their top byte: 0x00 an effect (low byte; bits 8-13 its volume and 16-21
// its pan for a placed kind), 0x01 a song or song command, 0x02 an effects file, 0xE0 a stream, 0xFE a wave bank, 0xFF
// settings.
#ifndef SD_H
#define SD_H

// the stream: 0 none, 1 to start, 2 to 4 starting, 5 playing, 6 ending, 7 to stop
extern unsigned int str_status;
extern int str_late;                    // the stream's data did not come in time
extern int str_irq;                     // the interrupts counted (which half of the blank sample is next)
extern unsigned int str_play_pos;       // the stream's play position in the SPU buffer
extern int str_end_pos;                 // where in the SPU buffer the stream ends; -1 at once

void SdMain(void);                      // task 5, started by main_task
unsigned char *SD_SngDataLoadInit(void); // where the CD reads a song
void sd_sng_loaded(void);               // run when a song or effects are in
unsigned char *sd_se_load_buf(void);    // where the CD reads effects
unsigned char *LoadInit(void);          // where the CD reads a wave bank
unsigned char *sd_wave_load_feed(unsigned char *end); // takes each part of a wave bank; returns where the next goes
void sd_wave_load_end(void);            // run when a wave bank is in
int sd_task_active(void);               // 1 once SdMain runs
int sd_str_play(void);                  // 1 while a stream plays
int sd_set_cli(int code, int b);        // sd_set(code); 0
int sd_str_pos(void);                   // the stream's position, for a clock to follow; -1 when none plays

#endif
