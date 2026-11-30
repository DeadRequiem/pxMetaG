// The sound driver (0x80084428-0x8008BD3C): two tasks, SdMain (loading, the stream's start and stop) and SdInt (each
// tick); songs of up to 13 tracks and effects in 8 slots, read as 4-byte commands into the values of voices 0 to 20
// for the SPU; the stream (sd_str_feed) on voices 21 and 22, timed by the SPU's interrupt on voice 23's blank
// sample; wave banks read by the CD (cdstage.c). What is read from the development PC fails here: its file
// functions are empty.

#include "sdk.h"
#include "fs.h"
#include "mts_new.h"
#include "sd.h"

// An effect's slot: se_playing and se_request, eight of each.
typedef struct {
    unsigned char pri;                  // 255: sd_se_play2's
    unsigned char kind;                 // set: placed (volume and pan from the code, reverb by sd_reverb_mode)
    unsigned char chr;                  // an effect of the same character takes its slot
    unsigned char f3;
    unsigned char *addr;                // the track's data
    unsigned int code;                  // the effect's sound code
} sd_se_slot;

// A track: 13 of the song, then 8 of effects (sd_tracks). Fine values are 256 times the value; a pitch is notes times
// 256.
typedef struct {
    unsigned char *mptr;                // the data read next
    unsigned char note_left;            // ticks left of the note
    unsigned char gate_left;            // ticks left before its key off
    unsigned char length;               // the note's ticks
    unsigned char gate;                 // the part of them keyed on, in percent
    unsigned char loop1_count;
    unsigned char loop2_count;
    int loop1_vol;                      // added at each pass
    int loop2_vol;
    int loop1_pitch;                    // fine, added at each pass
    int loop2_pitch;
    unsigned char *loop1_start;
    unsigned char *loop2_start;
    unsigned char *segno;               // where 0xEC goes back to; 0 keys the voice off
    unsigned char repeat;               // 0xEE's passes: on, back to repeat_start, on from repeat_end
    unsigned char *repeat_start;
    unsigned char *repeat_end;
    unsigned char vol_move;             // ticks left of a volume move
    int volume;                         // fine
    int vol_step;
    int vol_target;
    unsigned char velocity;
    unsigned char pan_move;             // ticks left of a pan move
    int pan_fine;
    int pan_step;
    int pan_target;
    unsigned char pan;                  // 0 to 40, 20 the middle
    unsigned char f55;                  // set, a tone's pan is not taken; nothing sets it
    unsigned char pan_own;              // 0xDD's first byte: set, a tone's pan is not taken
    unsigned char porta_left;           // a slide's ticks left (between notes: on while set)
    unsigned char porta_wait;           // ticks before it starts
    int pitch;                          // fine
    int porta_step;
    int porta_target;
    unsigned char porta_time;           // 0xE5's ticks, or 0xE6's speed (256ths of the way a tick)
    unsigned char porta_delay;
    unsigned char porta_mode;           // 1 between notes (0xE6), 0 into each note from porta_ofs (0xE5)
    int porta_ofs;                      // fine: the note starts this far below (a negative byte: above)
    unsigned char vib_count;            // ticks of the delay so far
    unsigned int vib_tick;              // vib_rate added each tick, a step at 256
    unsigned char vib_phase;            // 0 to 63, the second half negative
    unsigned char vib_step;
    unsigned char vib_fade_count;
    unsigned int vib_now;               // the depth brought in so far
    unsigned int vib_depth;
    unsigned char vib_delay;
    unsigned char vib_fade;             // ticks to bring the depth in
    unsigned char vib_rate;
    int vib_fade_step;
    unsigned int rnd_tick;              // rnd_rate added each tick, a step past 256
    int rnd_index;                      // into sd_random_table
    unsigned char rnd_rate;
    int rnd_mask;
    unsigned char trm_phase;
    unsigned char trm_count;            // ticks of the delay so far
    unsigned char trm_depth;
    unsigned char trm_rate;
    unsigned char trm_delay;
    int tone;
    int transpose;                      // notes
    unsigned int decvol;                // the tone's: taken off the volume
    int detune;                         // fine
    unsigned int tempo_tick;            // tempo added each tick, a step at 256
    unsigned char tempo;
    unsigned int tempo_step;
    unsigned char tempo_move;           // ticks left of a tempo move
    unsigned int tempo_fine;
    unsigned char tempo_target;
    int tie;                            // set by a rest or tie, cleared by a note; not read
    unsigned char sample_note;          // the tone's
    signed char sample_fine;
    unsigned short rr;                  // the tone's release rate, the voice's at each note
} sd_track;

// A voice's values for the SPU (sd_voices: voices 0 to 22; voice 23 plays the stream's blank sample, set
// apart), each group with the flag that it has changed.
typedef struct {
    unsigned short vol_l;
    unsigned short vol_r;
    int vol_set;                        // set: sd_voice_update sends vol_l and vol_r
    unsigned short pitch;
    int pitch_set;
    int addr;                           // from spu_wave_start_ptr
    int addr_set;
    int a_mode;
    unsigned short ar;
    unsigned short dr;
    int ad_set;
    int s_mode;
    unsigned short sr;
    unsigned short sl;
    int s_set;
    int r_mode;
    unsigned short rr;
    int r_set;
} sd_voice;

// A tone of the wave bank's tone table (voice_tbl).
struct sd_wave {
    unsigned int addr;
    unsigned char note;
    signed char fine;
    unsigned char a_mode;
    unsigned char ar;
    unsigned char dr;
    unsigned char s_mode;
    unsigned char sr;
    unsigned char sl;
    unsigned char r_mode;
    unsigned char rr;
    unsigned char pan;
    unsigned char decvol;
};

// An effect of se_table, or of an effects file's header (16 bytes, effects 128 and above).
typedef struct {
    unsigned char pri;
    unsigned char count;
    unsigned char kind;
    unsigned char chr;
    unsigned char *addr[3];
} sd_se_def;

extern int str_pos;                     // the stream's position (sd_str_pos); -1 when none plays
extern unsigned char *str_free;         // a stream block to free next tick
extern void (*sd_cmd_table[])(void);    // the commands' functions (0x80 to 0xFF)
extern unsigned char sd_random_table[]; // the random pitch's values
extern unsigned char sd_vibrato_table[]; // the vibrato's shape
extern int sd_pan_table[];              // pan to a side's volume (0-40)
extern int se_pan_table[];              // an effect's pan to a side's volume (0-64)
extern unsigned int sd_pitch_table[];   // notes' SPU pitches
// the effects built in (0-127): priority, tracks, kind, character, the tracks' data
extern sd_se_def se_table[];
extern unsigned int sd_voice_bits[];    // each voice's bit
extern unsigned char sd_blank_data[];   // the blank sample (silence, looped)
extern unsigned char str_silence[4096]; // silence written to the stream's buffer when its data is late
// the stack sd_launch gives SdMain (task 5); nothing calls sd_launch: main_task gives SdMain sd_task_stack
extern char sd_launch_stack[2048];
extern char sd_int_stack[2048];         // SdInt's stack
extern int sd_str_stop_req;             // set, SdMain stops the stream (sd_str_stop)
extern int sd_debug_mode;               // '-d' given to sd_launch
extern unsigned char *str_block;        // the stream's block being written
extern int str_mono_half;               // a mono stream's second half written
extern int str_silent;                  // silence written for the right side last (no data came)
extern int str_irq_count;               // interrupts counted to step the stream's position by its rate
extern int sd_print_fg;                 // set, sd_set prints each code
extern int se_tracks;                   // the tracks of the effect being given slots
extern int sng_syukan_cut;              // the Syukan mode's turn down of the song
extern unsigned int blank_data_addr;
extern unsigned char *CDLOAD_BUF;
extern int se_fp;
extern int sd_sng_code_buf[16];         // the song codes queued for sd_tick (16)
extern unsigned char *str_header;
extern int sng_fadein_step;             // the song's fade in step
extern unsigned int spu_bgm_start_ptr_l;
extern int sd_reverb_on;                // voices to have reverb set
// the eight effects playing: priority, kind (placed or not), character, data and code
extern sd_se_slot se_playing[8];
extern unsigned int spu_bgm_start_ptr_r;
extern unsigned int str_fadein_step;    // the stream's fade in step
extern unsigned int sd_cmd;             // the command (or note) being done
extern unsigned int sd_arg1;            // its first argument
extern unsigned int sd_arg2;            // its second argument
extern unsigned int sd_arg3;            // its third argument
extern sd_se_slot se_request[8];        // the eight effects asked for, as se_playing
extern unsigned int wave_spu_pos;       // where in the SPU's wave memory a wave bank's samples go next
extern int str_reverb_mode;             // the stream may have reverb (sd_set 0xFF000009)
extern int sng_str_cut;                 // the turn down of the song while a stream that asks for it plays
extern int sng_status;                  // the song: 0 none, 1 to load, 2 loaded, 3 playing, 4 ended
extern unsigned int str_volume;         // the stream's volume
extern int str_reverb;                  // the stream's own reverb (its code's bit 0)
extern int str_offset;                  // where in the stream's block the next write starts
extern unsigned int str_size;           // the stream's size
// set (sd_set 0xFF0000FE), an endless first loop (count 0) is left once; cleared at the end of that tick, or when an
// effect of priority 255 is given a slot
extern int sd_loop_exit;
extern int str_side;                    // the side written next: 0 right, 1 left
extern int str_unplay_size;
extern int sd_key_on_req;               // a note asks for its voice to be keyed on
extern int se_pan[8];                   // each effect slot's pan, 0 to 63 (its code's bits 16-21, 0 the middle)
extern int sng_fp;                      // the song file's handle
extern int D_800C1944;
extern unsigned char *wave_header;
extern int sd_code_set;                 // sd_sng_code_buf's next free place
extern unsigned int sd_track_no;        // the track being stepped (0-12 song, 13-20 effects)
extern int se_volume[8];                // each effect slot's volume (its code's bits 8-13)
extern int sd_reverb_off;               // voices to have reverb cleared
extern SpuVoiceAttr sd_blank_attr;      // voice 23's attributes: the blank sample that gives the stream's interrupt
extern int str_fp;                      // the stream file's handle
extern int sng_fade_out;                // the song has faded out (and goes on)
extern unsigned int sd_keys_on;         // voices to be keyed on
extern int str_mono;                    // the stream is mono
extern int str_fade_end;                // the stream's fade has ended (2 once SdMain has seen it)
extern unsigned int wave_left;          // bytes of a wave bank's samples still to send
extern unsigned int wave_state;         // a wave bank's load: 1 started, 2 from the development PC, 3 sending
extern unsigned char *se_data;
extern int sd_code_read;                // sd_sng_code_buf's next code
extern int se_load_code;                // the effects file to load
extern int sng_kaihi;                   // the Kaihi mode is on
extern int wave_fp;                     // the wave file's handle
extern int sng_paused;                  // the song is paused
extern int sd_keys_off;                 // voices to be keyed off
extern sd_track sd_tracks[21];          // the tracks: 13 of the song, 8 of effects
extern int D_800C2B74;
extern int D_800C2B78;
extern unsigned int str_spu_half;       // the SPU buffer's half the stream plays from (0 or 0x1000)
extern int D_800C2B80;
extern int sng_fadein_code;             // a fade in kept for the next song
extern unsigned char *sng_data;
extern int sng_load_code;               // the song to load
extern int sng_fade_step[13];           // each song track's fade step
extern char sd_path[];                  // the development PC's file path
extern unsigned int sd_tracks_done;     // the tracks that have ended
extern unsigned int str_fadein_code;    // a fade in kept for the next stream
extern int str_code;                    // the stream's code; -1 while it fades out to stop
extern unsigned int str_fadeout_step;   // the stream's fade out step
extern int sng_code;                    // the song's code; -1 while it fades out to stop
extern int sd_load_log_buf[];           // passed to sd_load_log
extern unsigned int str_rate;           // the stream's pitch (rate)
extern unsigned char *wave_src;         // where in the CD buffer a wave bank's samples are read from next
extern int sd_mono;                     // mono output
extern int sng_syukan;                  // the Syukan mode is on
extern unsigned char *D_800C2C7C;
extern int sng_faded;                   // the song tracks that have faded out
extern unsigned int str_total;          // the stream's size, from its header
extern unsigned char *se_header;
extern unsigned int sd_track_bit;       // the bit of the track being stepped
extern int wave_code;                   // the wave bank to load
extern unsigned int spu_wave_start_ptr;
extern struct sd_wave *voice_tbl;
extern int sng_fade_level[13];          // each song track's fade level
extern unsigned char sd_drum_base;      // added to a drum note for its tone ('N')
extern unsigned char *sd_mptr;          // the track's data being read
extern int sd_reverb_mode;              // reverb on for voices that ask for it
extern int wave_code_loaded;            // the wave bank loaded
extern sd_track *sd_cur_track;          // the track being stepped
extern int str_cut_song;                // the stream turns the song down
extern unsigned int str_fade_volume;    // the stream's fade's volume
extern char sd_spu_malloc[];            // SpuInitMalloc's table
extern unsigned int wave_size;          // the bytes of a wave bank sent this time
extern sd_voice sd_voices[23];          // each voice's values and which have changed
extern int sng_kaihi_cut;               // the Kaihi mode's tempo cut
extern unsigned int sng_track_volume[13]; // each song track's volume after the fades
extern int sd_task_status;

void sd_launch(int argc, char **argv);
void sd_load_log(int *log, int error, int code);
void SdInt(void);
void sd_init(void);
void sd_quit(void);
void sd_key_off(unsigned long voices);
void sd_str_stop(void);
void sd_str_halt(void);
void sd_key_on(unsigned long voices);
int sd_mem_alloc(void);
void sd_str_fadein(unsigned int n);
int sd_str_fadeout(unsigned int n);
int sd_str_fadeout_stop(unsigned int n);
int StartStream(void);
void sd_str_irq(void);
void func_800852B4(void);
void func_800852BC(void);
int sd_str_feed(void);
void sd_str_close(void);
void sd_str_next(void);
int LoadSeFile(void);
int LoadWaveFile(void);
void sd_wave_file_next(void);
void func_8008645C(void);
int sd_file_open(int code, int mode);
int sd_file_read(int fd, unsigned char *buf, int size);
int sd_file_close(int fd, int mode);
void sd_str_fadein_next(void);
int sd_str_volume(void);
void sd_code_name(unsigned int code, char *name);
unsigned char sd_hex_digit(unsigned int n);
void sd_se_load_clear(void);
int sd_wave_load_start(unsigned char *end);
void sd_tick(void);
void sd_sng_fadein(unsigned int code);
int sd_sng_fadeout_pause(unsigned int code);
int sd_sng_fadeout_stop(unsigned int code);
int sd_sng_kaihi(void);
void sd_sng_start_fade(void);
void sd_sng_fade_tick(void);
void sd_sng_kaihi_tick(void);
int LoadSngData(void);
void sd_tracks_init(void);
void sd_sng_tracks(unsigned int code);
void se_adrs_set(int n);
void sd_track_init(sd_track *t);
int sd_track_tick(void);
int sd_track_read(void);
void sd_note_set(void);
void sd_release_set(void);
void sd_note_on(void);
void sd_porta_set(int target);
void sd_volume_tick(void);
void sd_pan_tick(void);
void sd_release_fast(void);
void sd_track_step(void);
void sd_porta_step(void);
int sd_vibrato(void);
int sd_vibrato_tri(int x);
void sd_porta_next(void);
void sd_track_between(void);
int sd_random(void);
void sd_tempo_tick(void);
void sd_volume_set(unsigned char n);
void sd_cmd_rest(void);
void sd_cmd_tie(void);
void sd_cmd_tone_d2(void);
void sd_cmd_tone_d3(void);
void sd_cmd_tone_d4(void);
void sd_cmd_f1(void);
void sd_cmd_pan(void);
void sd_cmd_pan_move(void);
void sd_cmd_vibrato(void);
void sd_cmd_vibrato_fade(void);
void sd_cmd_random(void);
void sd_cmd_loop1(void);
void sd_cmd_loop1_end(void);
void sd_cmd_loop2(void);
void sd_cmd_loop2_end(void);
void sd_cmd_segno(void);
void sd_cmd_dalsegno(void);
void sd_cmd_tempo(void);
void sd_cmd_tempo_move(void);
void sd_cmd_transpose(void);
void sd_cmd_tremolo(void);
void sd_cmd_volume(void);
void sd_cmd_volume_move(void);
void sd_cmd_porta(void);
void sd_cmd_slide(void);
void sd_cmd_detune(void);
void sd_cmd_e4(void);
void sd_cmd_f4(void);
void sd_cmd_f5(void);
void sd_cmd_reverb_on(void);
void sd_cmd_reverb_off(void);
void sd_cmd_repeat(void);
void sd_cmd_repeat_end(void);
void func_8008A390(void);
void sd_cmd_ads(void);
void sd_cmd_sr(void);
void sd_cmd_rr(void);
void func_8008A4DC(void);
void func_8008A4E4(void);
void sd_cmd_end(void);
void sd_cmd_none(void);
void sd_voice_update(void);
void sd_voice_all_off(void);
void sd_sng_off(void);
void sd_se_off(int n);
void sd_pause_on(void);
void sd_pause_off(void);
void sd_key_on_track(void);
void sd_key_off_track(void);
void sd_tone_set(unsigned char n);
void sd_pan_set(unsigned char pan);
void sd_volume_out(unsigned int v);
void sd_pitch_out(int pitch);
void sd_drum_set(unsigned char n);
int sd_sng_play(void);
int sd_se_play(void);
int sd_se_play2(void);
void sd_set_path(char *path);
int sd_sng_code(void);
void func_8008B2F4(void);
void sd_xa_on(void);
void sd_xa_off(void);
int sd_se_set(unsigned int code);
void sd_set(int code);

// Nothing calls it: main_task starts SdMain itself, on sd_task_stack.
void sd_launch(int argc, char **argv)
{
    int i;

    sd_debug_mode = 0;
    printf("SOUND_LAUNCH(argc:%d)\n", argc);
    for (i = 0; i < argc; i++) {
        if (argv[i][0] == '-' && argv[i][1] == 'd') {
            sd_debug_mode = 1;
        }
        printf("ARG%d:[%s]\n", i, argv[i]);
    }
    mts_set_stack(5, sd_launch_stack + sizeof(sd_launch_stack), sizeof(sd_launch_stack));
    mts_sta_tsk(5, SdMain, sd_launch_stack + sizeof(sd_launch_stack));
}

// Given a load from the development PC's outcome (0, or -4 when the file would not open) and the file's code.
void sd_load_log(int *log, int error, int code)
{
}

// Task 5. Each time it is woken: a song from the development PC, the stream started or stopped by str_status, an
// effects file from the development PC.
void SdMain(void)
{
    sd_task_status = 0;
    printf("Start Task:SdMain\n");
    sd_mem_alloc();
    mts_set_stack(1, sd_int_stack + sizeof(sd_int_stack), sizeof(sd_int_stack));
    mts_sta_tsk(1, SdInt, sd_int_stack + sizeof(sd_int_stack));
    mts_slp_tsk();
    sd_task_status = 128;
    while (1) {
        mts_slp_tsk();
        if (sng_status == 1) {
            if (LoadSngData()) {
                sng_status = 0;
            } else {
                sng_status = 2;
            }
        }
        if (str_fade_end == 1) {
            str_fade_end = 2;
        }
        if (sd_str_stop_req) {
            sd_str_stop();
            sd_str_stop_req = 0;
        }
        switch (str_status) {
        case 1:
            if (StartStream()) {
                str_status = 0;
            } else {
                str_status = 2;
                str_side = 0;
            }
            break;
        case 2:
        case 3:
        case 4:
        case 5:
            func_800852BC();
            break;
        case 6:
            break;
        case 7:
            sd_str_stop();
            printf("***BGM Terminate***\n");
            break;
        }
        if (se_load_code) {
            LoadSeFile();
        }
    }
}

// Task 1. Each round: a tick of songs and effects, the stream's volume and the stream fed; SdMain is woken whenever the
// SPU's transfer has ended.
void SdInt(void)
{
    char unused[104];

    printf("Start Task:SdInt\n");
    sd_init();
    mts_wup_tsk(5);
    while (1) {
        mts_receive(-1, 0);
        sd_tick();
        if (SpuIsTransferCompleted(0) == 1) {
            func_8008645C();
            mts_wup_tsk(5);
        }
        sd_str_volume();
        if (SpuIsTransferCompleted(0) == 1) {
            sd_str_next();
            mts_wup_tsk(5);
        }
    }
}

// Voice 23 plays the blank sample, silent and looped, so that the SPU's interrupt at each half of it (sd_str_irq) keeps
// the stream's time.
void sd_init(void)
{
    SpuCommonAttr common;
    SpuReverbAttr reverb;
    int i;

    SpuInit();
    SpuInitMalloc(24, sd_spu_malloc);
    common.mask = 3;
    common.mvol.left = 0;
    common.mvol.right = 0;
    SpuSetCommonAttr(&common);
    SpuSetPitchLFOVoice(0, 0xFFFFFF);
    SpuSetNoiseVoice(0, 0xFFFFFF);
    SpuSetReverb(0);
    SpuSetTransferMode(0);
    blank_data_addr = SpuMalloc(512);
    printf("blank_data_addr=%x\n", blank_data_addr);
    spu_wave_start_ptr = SpuMalloc(0x73E00);
    printf("spu_wave_start_ptr=%x\n", spu_wave_start_ptr);
    spu_bgm_start_ptr_r = SpuMalloc(8192);
    printf("spu_bgm_start_ptr_r=%x\n", spu_bgm_start_ptr_r);
    spu_bgm_start_ptr_l = SpuMalloc(8192);
    if (spu_bgm_start_ptr_l == -1) {
        printf("SPU Buffer Over!!\n");
    } else {
        printf("spu_bgm_start_ptr_l=%x\n", spu_bgm_start_ptr_l);
    }
    SpuSetReverb(0);
    SpuReserveReverbWorkArea(1);
    SpuClearReverbWorkArea(4);
    reverb.mask = 1;
    reverb.mode = 4;
    if (SpuSetReverbModeParam(&reverb)) {
        printf("SPU Reverb Buffer Over!!\n");
    }
    reverb.mask = 6;
    reverb.depth.left = 0x4000;
    reverb.depth.right = 0x4000;
    SpuSetReverbDepth(&reverb);
    SpuSetReverb(1);
    sd_reverb_off = 0;
    sd_reverb_on = 0x1FFF;
    SpuSetReverbVoice(1, 0x1FFF);
    sd_tracks_init();
    wave_state = 0;
    str_status = 0;
    for (i = 0; i < 8; i++) {
        se_playing[i].code = 0;
    }
    SpuSetTransferStartAddr(blank_data_addr);
    SpuWrite(sd_blank_data, 512);
    SpuIsTransferCompleted(1);
    SpuSetIRQ(0);
    SpuSetIRQAddr(blank_data_addr);
    str_irq = 0;
    SpuSetIRQCallback(sd_str_irq);
    SpuSetIRQ(1);
    sd_blank_attr.mask = 0xFF93;
    sd_blank_attr.voice = 0x800000;
    sd_blank_attr.pitch = 4096;
    sd_blank_attr.a_mode = 1;
    sd_blank_attr.s_mode = 1;
    sd_blank_attr.volume.left = 0;
    sd_blank_attr.volume.right = 0;
    sd_blank_attr.r_mode = 3;
    sd_blank_attr.ar = 0;
    sd_blank_attr.dr = 0;
    sd_blank_attr.sr = 0;
    sd_blank_attr.rr = 0;
    sd_blank_attr.sl = 15;
    sd_blank_attr.addr = blank_data_addr;
    SpuSetVoiceAttr(&sd_blank_attr);
    sd_key_on(0x800000);
    common.mask = 3;
    common.mvol.left = 0x3FFF;
    common.mvol.right = 0x3FFF;
    SpuSetCommonAttr(&common);
}

void sd_quit(void)
{
    SpuSetIRQCallback(0);
    SpuSetKey(0, 0xFFFFFF);
    SpuQuit();
}

void sd_key_off(unsigned long voices)
{
    SpuSetKey(0, voices);
}

// Key status 2 (keyed off, still sounding) only reports a release rate other than 8.
void sd_str_stop(void)
{
    SpuVoiceAttr attr;

    switch (SpuGetKeyStatus(0x600000)) {
    case 0:
        break;
    case 1:
    case 3:
        SpuSetKey(0, 0x600000);
        break;
    case 2:
        attr.voice = 0x200000;
        SpuGetVoiceAttr(&attr);
        if (attr.rr != 8) {
            printf("SOUND ERROR:SPU OFF ENV ON(STR_TRACK_R=%x)\n", attr.rr);
        }
        attr.voice = 0x400000;
        SpuGetVoiceAttr(&attr);
        if (attr.rr != 8) {
            printf("SOUND ERROR:SPU OFF ENV ON(STR_TRACK_L=%x)\n", attr.rr);
        }
        break;
    }
    str_cut_song = 0;
    str_code = 0;
    if (str_fp) {
        sd_file_close(str_fp, 1);
        str_fp = 0;
    }
    str_status = 0;
    sd_str_close();
}

void sd_str_halt(void)
{
    switch (SpuGetKeyStatus(0x600000)) {
    case 0:
        break;
    case 2:
        break;
    case 1:
    case 3:
        SpuSetKey(0, 0x600000);
        break;
    }
    str_cut_song = 0;
    if (str_fp) {
        sd_file_close(str_fp, 1);
        str_fp = 0;
    }
    str_status = 0;
}

void sd_key_on(unsigned long voices)
{
    SpuSetKey(1, voices);
}

// From 0x801E0000: song data 16 KB, the wave header (the tone table first) 4 KB, the effects' header 2 KB and data 8
// KB, the CD buffer 96 KB, then the stream's header.
int sd_mem_alloc(void)
{
    sng_data = (unsigned char *)0x801E0000;
    printf("sng_data %X\n", 0x801E0000);
    wave_header = sng_data + 0x4000;
    printf("wave_header %X\n", wave_header);
    voice_tbl = (struct sd_wave *)wave_header;
    printf("voice_tbl %X\n", voice_tbl);
    se_header = wave_header + 0x1000;
    printf("se_header %X\n", se_header);
    se_data = se_header + 0x800;
    printf("se_data %X\n", se_data);
    CDLOAD_BUF = se_data + 0x2000;
    printf("CDLOAD_BUF %X %X %X\n", CDLOAD_BUF, 0x18000, CDLOAD_BUF + 0x18000);
    str_header = CDLOAD_BUF + 0x18000;
    printf("str_header %X\n", str_header);
    D_800C2C7C = CDLOAD_BUF;
    return 0;
}

void sd_str_fadein(unsigned int n)
{
    str_fadein_step = str_volume / n;
    if (!str_fadein_step) {
        str_fadein_step = 1;
    }
    str_fadeout_step = 0;
}

// -1 when no stream plays or it is already silent.
int sd_str_fadeout(unsigned int n)
{
    if (!str_status || str_fade_volume == str_volume) {
        return -1;
    }
    str_fadeout_step = str_volume / n;
    if (!str_fadeout_step) {
        str_fadeout_step = 1;
    }
    str_fadein_step = 0;
    return 0;
}

// As sd_str_fadeout, the stream stopped once silent (str_code -1); also when a fade in's step is set.
int sd_str_fadeout_stop(unsigned int n)
{
    if (str_status && (str_fade_volume != str_volume || str_fadein_step)) {
        str_fadeout_step = str_volume / n;
        if (!str_fadeout_step) {
            str_fadeout_step = 1;
        }
        str_fadein_step = 0;
        str_code = -1;
        return 0;
    }
    printf("Canceled STR FadeOut(%x:%x:%x)", str_status, str_fade_volume, str_volume);
    return -1;
}

// The stream's first block: its size, volume and pitch, mono (byte 8 is 1) and whether it turns the song down (byte 9).
int StartStream(void)
{
    if (!str_fadein_code) {
        str_fadein_step = 0;
        str_fade_volume = 0;
        str_fadeout_step = 0;
    }
    str_fade_end = 0;
    str_pos = -1;
    FS_StreamOpen();
    str_header = (unsigned char *)FS_StreamGetData(2);
    if (!str_header) {
        printf("Stream:File Pos Error\n");
        FS_StreamClose();
        return -1;
    }
    str_total = str_header[0] << 24;
    str_total |= str_header[1] << 16;
    str_total |= str_header[2] << 8;
    str_total |= str_header[3];
    str_size = str_total;
    str_unplay_size = str_total;
    str_volume = str_header[4] << 8;
    str_volume |= str_header[5];
    str_rate = str_header[6] << 8;
    str_rate |= str_header[7];
    if (str_header[8] == 1) {
        str_mono = 1;
    } else {
        str_mono = 0;
    }
    str_cut_song = str_header[9];
    printf("StartStream(%x:vol=%x)\n", str_code, str_volume);
    if (str_fadein_code) {
        sd_str_fadein_next();
    }
    sd_key_off(0x600000);
    str_late = 0;
    stream_data_free((unsigned long *)str_header);
    D_800C2B80 = 0;
    D_800C1944 = 0;
    return 0;
}

// The SPU's interrupt, at each half of the blank sample: the stream's play position on by 256 bytes, at pitch 2048
// every other time and at 3072 three times in four.
void sd_str_irq(void)
{
    switch (str_status & 0xF) {
    case 2:
    case 3:
        break;
    case 4:
        str_irq_count = 0;
        break;
    case 5:
        switch (str_rate) {
        case 2048:
            if (str_irq_count++ & 1) {
                str_play_pos = (str_play_pos + 256) & 0x1FFF;
            }
            break;
        case 3072:
            if (str_irq_count++ & 3) {
                str_play_pos = (str_play_pos + 256) & 0x1FFF;
            }
            break;
        default:
            str_play_pos = (str_play_pos + 256) & 0x1FFF;
            break;
        }
        break;
    case 6:
        switch (str_rate) {
        case 2048:
            if (str_irq_count++ & 1) {
                str_play_pos = (str_play_pos + 256) & 0x1FFF;
            }
            break;
        case 3072:
            if (str_irq_count++ & 3) {
                str_play_pos = (str_play_pos + 256) & 0x1FFF;
            }
            break;
        default:
            str_play_pos = (str_play_pos + 256) & 0x1FFF;
            break;
        }
        break;
    }
    mts_isend(1);
    if (!(str_irq & 1)) {
        SpuSetIRQAddr(blank_data_addr + 256);
    } else {
        SpuSetIRQAddr(blank_data_addr);
    }
    str_irq++;
    SpuSetIRQ(3);
}

void func_800852B4(void)
{
}

void func_800852BC(void)
{
}

// The first blocks into both buffers and the voices keyed on, then each half of the buffers written as the play
// position leaves it (silence when no data has come: str_late), until the end.
int sd_str_feed(void)
{
    SpuVoiceAttr attr;
    int ret;
    int next;
    int n;

    ret = 0;
    if (str_free) {
        stream_data_free((unsigned long *)str_free);
        str_free = 0;
    }
    switch (str_status & 0xF) {
    case 2:
        if (!str_side) {
            if (sd_reverb_mode && str_reverb && str_reverb_mode) {
                SpuSetReverbVoice(1, 0x600000);
            } else {
                SpuSetReverbVoice(0, 0x600000);
            }
            str_block = (unsigned char *)FS_StreamGetData(1);
            if (!str_block) {
                str_status = 7;
                break;
            }
            D_800C2B74 = 0;
            str_offset = 0;
            str_block[1] |= 4;
            SpuSetTransferStartAddr(spu_bgm_start_ptr_r);
            SpuWrite(str_block, 4096);
            if (!str_mono) {
                str_offset = 4096;
                str_unplay_size -= 4096;
            }
            str_side = 1;
            str_pos = -1;
        } else {
            str_block[str_offset + 1] |= 4;
            SpuSetTransferStartAddr(spu_bgm_start_ptr_l);
            SpuWrite(str_block + str_offset, 4096);
            str_offset += 4096;
            str_unplay_size -= 4096;
            if (!str_mono) {
                str_free = str_block;
                str_block = (unsigned char *)FS_StreamGetData(1);
                if (!str_block) {
                    str_status = 7;
                    break;
                }
                str_offset = 0;
            }
            str_side = 0;
            str_status++;
        }
        ret = 1;
        break;
    case 3:
        if (str_unplay_size == 0 || str_unplay_size < 0) {
            str_status++;
        }
        if (!str_side) {
            str_block[str_offset + 4081] |= 1;
            SpuSetTransferStartAddr(spu_bgm_start_ptr_r + 4096);
            SpuWrite(str_block + str_offset, 4096);
            if (!str_mono) {
                str_offset += 4096;
                str_unplay_size -= 4096;
            }
            str_side = 1;
        } else {
            str_block[str_offset + 4081] |= 1;
            SpuSetTransferStartAddr(spu_bgm_start_ptr_l + 4096);
            SpuWrite(str_block + str_offset, 4096);
            str_unplay_size -= 4096;
            str_free = str_block;
            str_block = (unsigned char *)FS_StreamGetData(1);
            str_offset = 0;
            str_side = 0;
            str_status++;
        }
        ret = 1;
        break;
    case 4:
        attr.mask = 0xFF93;
        attr.voice = 0x200000;
        attr.volume.left = 0;
        attr.volume.right = 0;
        attr.a_mode = 1;
        attr.s_mode = 1;
        attr.r_mode = 3;
        attr.ar = 16;
        attr.dr = 0;
        attr.sr = 0;
        attr.rr = 8;
        attr.sl = 15;
        attr.pitch = str_rate;
        attr.addr = spu_bgm_start_ptr_r;
        SpuSetVoiceAttr(&attr);
        attr.mask = 0xFF93;
        attr.voice = 0x400000;
        attr.volume.left = 0;
        attr.volume.right = 0;
        attr.a_mode = 1;
        attr.s_mode = 1;
        attr.r_mode = 3;
        attr.ar = 16;
        attr.dr = 0;
        attr.sr = 0;
        attr.rr = 8;
        attr.sl = 15;
        attr.pitch = str_rate;
        attr.addr = spu_bgm_start_ptr_l;
        SpuSetVoiceAttr(&attr);
        str_play_pos = 0;
        sd_key_on(0x600000);
        str_spu_half = 4096;
        str_silent = 0;
        str_pos = 0;
        str_status++;
        if (str_unplay_size == 0 || str_unplay_size < 0) {
            if (str_total > 768) {
                str_end_pos = (str_total - 768) & ~0xFF;
            } else {
                str_end_pos = 256;
            }
            str_status++;
        }
        break;
    case 5:
        if (str_block && !str_silent) {
            str_pos++;
        }
        if (str_spu_half == (str_play_pos & 0x1000) || str_side || str_silent) {
            ret = 1;
            if (str_block && !str_silent) {
                next = 0;
                str_late = 0;
                if (str_mono) {
                    str_mono_half = 0;
                }
                if (str_play_pos >= 4096) {
                    if (!str_side) {
                        SpuSetTransferStartAddr(spu_bgm_start_ptr_r);
                        str_side = 1;
                    } else {
                        SpuSetTransferStartAddr(spu_bgm_start_ptr_l);
                        str_side = 0;
                        str_spu_half = (str_spu_half + 4096) & 0x1FFF;
                        if (!str_mono) {
                            next = 1;
                        } else {
                            str_mono_half = 1;
                        }
                    }
                    (str_block + str_offset)[1] |= 4;
                } else {
                    if (!str_side) {
                        str_side = 1;
                        SpuSetTransferStartAddr(spu_bgm_start_ptr_r + 4096);
                    } else {
                        str_side = 0;
                        str_spu_half = (str_spu_half + 4096) & 0x1FFF;
                        SpuSetTransferStartAddr(spu_bgm_start_ptr_l + 4096);
                        next = 1;
                        if (str_mono) {
                            str_mono_half = 1;
                        }
                    }
                    (str_block + str_offset)[4081] |= 1;
                }
                SpuWrite(str_block + str_offset, 4096);
                if (str_mono) {
                    if (str_mono_half) {
                        str_offset += 4096;
                        if ((unsigned int)str_unplay_size <= 4096) {
                            str_offset = 0;
                            n = str_unplay_size + 4096;
                            str_end_pos = (((str_play_pos + n) & ~0xFF) - 768) & 0x1FFF;
                            str_status++;
                        } else {
                            str_unplay_size -= 4096;
                        }
                    }
                } else {
                    str_offset += 4096;
                    if ((unsigned int)str_unplay_size > 4096) {
                        str_unplay_size -= 4096;
                    } else {
                        if (str_side) {
                            printf("\nSOUND STREAMING ERROR:NO LAST LEFT DATA\n");
                        }
                        printf("str_unplay_size=%x\n", str_unplay_size);
                        str_offset = 0;
                        n = str_unplay_size + 4096;
                        str_end_pos = (((str_play_pos + n) & ~0xFF) - 768) & 0x1FFF;
                        str_status++;
                    }
                }
                if (next) {
                    str_free = str_block;
                    str_block = (unsigned char *)FS_StreamGetData(1);
                    str_offset = 0;
                }
            } else {
                str_late = 1;
                printf("*");
                if (str_play_pos >= 4096) {
                    if (!str_silent) {
                        SpuSetTransferStartAddr(spu_bgm_start_ptr_r);
                        str_silent = 1;
                    } else {
                        SpuSetTransferStartAddr(spu_bgm_start_ptr_l);
                        str_silent = 0;
                        str_spu_half = (str_spu_half + 4096) & 0x1FFF;
                    }
                    str_silence[1] = 6;
                    str_silence[4081] = 2;
                    SpuWrite(str_silence, 4096);
                } else {
                    if (!str_silent) {
                        str_silent = 1;
                        SpuSetTransferStartAddr(spu_bgm_start_ptr_r + 4096);
                    } else {
                        str_silent = 0;
                        str_spu_half = (str_spu_half + 4096) & 0x1FFF;
                        SpuSetTransferStartAddr(spu_bgm_start_ptr_l + 4096);
                    }
                    str_silence[1] = 2;
                    str_silence[4081] = 3;
                    SpuWrite(str_silence, 4096);
                }
                if (!str_silent && str_spu_half) {
                    str_free = str_block;
                    str_block = (unsigned char *)FS_StreamGetData(1);
                    if (!str_block && stream_is_ended()) {
                        str_end_pos = -1;
                        str_status++;
                        break;
                    }
                }
            }
        }
        if (stream_is_stopped()) {
            str_end_pos = -1;
            str_status++;
        }
        break;
    case 6:
        if (str_play_pos == str_end_pos || str_end_pos == -1) {
            attr.mask = 0x4000;
            attr.voice = 0x200000;
            attr.rr = 8;
            SpuSetVoiceAttr(&attr);
            attr.mask = 0x4000;
            attr.voice = 0x400000;
            attr.rr = 8;
            SpuSetVoiceAttr(&attr);
            sd_key_off(0x600000);
            str_pos = -1;
            str_status++;
        } else {
            str_pos++;
        }
        break;
    case 7:
        str_pos = -1;
        break;
    }
    return ret;
}

void sd_str_close(void)
{
    if (str_block) {
        stream_data_free((unsigned long *)str_block);
        str_block = 0;
    }
    if (str_free) {
        stream_data_free((unsigned long *)str_free);
        str_free = 0;
    }
    str_late = 0;
    FS_StreamClose();
}

void sd_str_next(void)
{
    sd_str_feed();
}

// The development PC's file functions are empty here (-1): always fails.
int LoadSeFile(void)
{
    if (se_fp) {
        printf("ERROR:SE File Already Opened.\n");
        sd_file_close(se_fp, 4);
        se_fp = 0;
    }
    se_fp = sd_file_open(se_load_code, 4);
    if (se_fp < 0) {
        se_fp = 0;
        printf("LoadSeFile:File Open Error(%x)\n", se_load_code);
        sd_load_log(sd_load_log_buf, -4, se_load_code);
        return -1;
    }
    sd_file_read(se_fp, se_header, 10240);
    sd_file_close(se_fp, 4);
    se_load_code = 0;
    se_fp = 0;
    return 0;
}

// The development PC's file functions are empty here (-1): always fails.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int LoadWaveFile(void)
{
    unsigned int offset;
    unsigned char *dst;
    unsigned int size;

    if (wave_fp) {
        printf("ERROR:Wave File Already Opened.\n");
        sd_file_close(wave_fp, 2);
        wave_fp = 0;
    }
    wave_fp = sd_file_open(wave_code, 2);
    if (wave_fp < 0) {
        wave_fp = 0;
        printf("LoadWaveFile:File Open Error(%x)\n", wave_code);
        sd_load_log(sd_load_log_buf, -4, wave_code);
        wave_code = 0;
        return -1;
    }
    sd_file_read(wave_fp, CDLOAD_BUF, 0x18000);
    sd_drum_base = 'N';
    offset = CDLOAD_BUF[0] << 24 | CDLOAD_BUF[1] << 16 | CDLOAD_BUF[2] << 8 | CDLOAD_BUF[3];
    size = CDLOAD_BUF[4] << 24 | CDLOAD_BUF[5] << 16 | CDLOAD_BUF[6] << 8 | CDLOAD_BUF[7];
    printf("SUP OFFSET=%x:SIZE=%x\n", offset, size);
    dst = wave_header + offset;
    wave_src = CDLOAD_BUF + 16;
    memcpy(dst, wave_src, size);
    printf("    SRC=%x:DST=%x\n", wave_src, dst);
    wave_src += size;
    wave_spu_pos = wave_src[0] << 24;
    wave_spu_pos |= wave_src[1] << 16;
    wave_spu_pos |= wave_src[2] << 8;
    wave_spu_pos |= wave_src[3];
    wave_left = wave_src[4] << 24;
    wave_left |= wave_src[5] << 16;
    wave_left |= wave_src[6] << 8;
    wave_left |= wave_src[7];
    printf("BIN OFFSET=%x\n", wave_src);
    printf("SPU OFFSET=%x:SIZE=%x\n", wave_spu_pos, wave_left);
    wave_src += 16;
    if (0x17FE0 - size < wave_left) {
        wave_size = 0x17FE0 - size;
    } else {
        wave_size = wave_left;
    }
    wave_left -= wave_size;
    wave_code_loaded = wave_code;
    return 0;
}

// A wave bank's next part from the development PC.
void sd_wave_file_next(void)
{
    if (wave_left > 0x18000) {
        sd_file_read(wave_fp, CDLOAD_BUF, 0x18000);
        wave_size = 0x18000;
        wave_state = 2;
        wave_src = CDLOAD_BUF;
        wave_left -= 0x18000;
    } else if (wave_left) {
        sd_file_read(wave_fp, CDLOAD_BUF, wave_left);
        wave_src = CDLOAD_BUF;
        wave_size = wave_left;
        wave_left = 0;
        wave_state = 2;
    } else {
        wave_state = 0;
        sd_file_close(wave_fp, 2);
        printf("Complete Load Se:%x\n", wave_code);
        wave_fp = 0;
        sd_load_log(sd_load_log_buf, 0, wave_code);
    }
}

void func_8008645C(void)
{
}

// The development PC's file functions, empty in this executable.
int sd_file_open(int code, int mode)
{
    return -1;
}

int sd_file_read(int fd, unsigned char *buf, int size)
{
    return -1;
}

int sd_file_close(int fd, int mode)
{
    return -1;
}

// A fade in kept for the next stream (0xFF0000F8: 100 steps, 0xFF0000F9: 400; sd_set's for a stream playing
// are 200 and 500). Nothing steps a fade in, so that stream stays silent (docs/open-items.md).
void sd_str_fadein_next(void)
{
    if (str_fadein_code == 0xFF0000F8) {
        sd_str_fadein(100);
        str_fadein_code = 0;
        str_fade_volume = str_volume;
    } else if (str_fadein_code == 0xFF0000F9) {
        sd_str_fadein(400);
        str_fadein_code = 0;
        str_fade_volume = str_volume;
    }
}

// Mono: both sides of each voice at 166/256; else voice 21 the right side and voice 22 the left.
int sd_str_volume(void)
{
    SpuVoiceAttr attr;
    unsigned int vol;

    if (str_status >= 5) {
        if (str_fadeout_step) {
            str_fade_volume += str_fadeout_step;
            if (str_fade_volume >= str_volume) {
                if (str_code == -1) {
                    sd_key_off(0x600000);
                    str_status = 7;
                } else {
                    str_fade_end = 1;
                }
                str_fadeout_step = 0;
                str_fade_volume = str_volume;
            } else {
                str_fade_end = 0;
            }
        }
        vol = str_volume - str_fade_volume;
        attr.mask = 3;
        attr.voice = 0x200000;
        if (D_800C1944 && D_800C2B80 < 2) {
            attr.volume.left = 0;
            attr.volume.right = 0;
        } else if (sd_mono) {
            attr.volume.right = attr.volume.left = vol * 166 >> 8;
        } else {
            attr.volume.left = 0;
            attr.volume.right = vol;
        }
        SpuSetVoiceAttr(&attr);
        attr.mask = 3;
        attr.voice = 0x400000;
        if (D_800C1944 && D_800C2B80 < 2) {
            attr.volume.left = 0;
            attr.volume.right = 0;
        } else if (sd_mono) {
            attr.volume.right = attr.volume.left = vol * 166 >> 8;
        } else {
            attr.volume.left = vol;
            attr.volume.right = 0;
        }
        SpuSetVoiceAttr(&attr);
    }
    return 0;
}

// A code's file on the development PC: SG (song, .MDX), SE (effects, .EFX), SD (stream, .PCM) or WV (wave bank, .WVX),
// then the code's low six hex digits.
void sd_code_name(unsigned int code, char *name)
{
    if (code >= 0x01000000 && code <= 0x0100FFFF) {
        name[0] = 'S';
        name[1] = 'G';
        name[2] = sd_hex_digit(code >> 20 & 0xF);
        name[3] = sd_hex_digit(code >> 16 & 0xF);
        name[4] = sd_hex_digit(code >> 12 & 0xF);
        name[5] = sd_hex_digit(code >> 8 & 0xF);
        name[6] = sd_hex_digit(code >> 4 & 0xF);
        name[7] = sd_hex_digit(code & 0xF);
        name[8] = '.';
        name[9] = 'M';
        name[10] = 'D';
        name[11] = 'X';
        name[12] = 0;
        return;
    }
    if (code >= 0x02000000 && code <= 0x0200FFFF) {
        name[0] = 'S';
        name[1] = 'E';
        name[2] = sd_hex_digit(code >> 20 & 0xF);
        name[3] = sd_hex_digit(code >> 16 & 0xF);
        name[4] = sd_hex_digit(code >> 12 & 0xF);
        name[5] = sd_hex_digit(code >> 8 & 0xF);
        name[6] = sd_hex_digit(code >> 4 & 0xF);
        name[7] = sd_hex_digit(code & 0xF);
        name[8] = '.';
        name[9] = 'E';
        name[10] = 'F';
        name[11] = 'X';
        name[12] = 0;
        return;
    }
    if (code >= 0xE0000000 && code <= 0xE000FFFF) {
        name[0] = 'S';
        name[1] = 'D';
        name[2] = sd_hex_digit(code >> 20 & 0xF);
        name[3] = sd_hex_digit(code >> 16 & 0xF);
        name[4] = sd_hex_digit(code >> 12 & 0xF);
        name[5] = sd_hex_digit(code >> 8 & 0xF);
        name[6] = sd_hex_digit(code >> 4 & 0xF);
        name[7] = sd_hex_digit(code & 0xF);
        name[8] = '.';
        name[9] = 'P';
        name[10] = 'C';
        name[11] = 'M';
        name[12] = 0;
    }
    if (code >= 0xFE000000 && code <= 0xFE00FFFF) {
        name[0] = 'W';
        name[1] = 'V';
        name[2] = sd_hex_digit(code >> 20 & 0xF);
        name[3] = sd_hex_digit(code >> 16 & 0xF);
        name[4] = sd_hex_digit(code >> 12 & 0xF);
        name[5] = sd_hex_digit(code >> 8 & 0xF);
        name[6] = sd_hex_digit(code >> 4 & 0xF);
        name[7] = sd_hex_digit(code & 0xF);
        name[8] = '.';
        name[9] = 'W';
        name[10] = 'V';
        name[11] = 'X';
        name[12] = 0;
    }
}

unsigned char sd_hex_digit(unsigned int n)
{
    n &= 0xF;
    if (n < 10) {
        n += '0';
    } else {
        n += 'a' - 10;
    }
    return n;
}

// Where the CD reads a song (cdstage.c).
unsigned char *SD_SngDataLoadInit(void)
{
    sng_code = 0;
    sng_status = 0;
    sd_sng_off();
    printf("SD_SngDataLoadInit\n");
    return sng_data;
}

// Run when the CD has read a song or effects.
void sd_sng_loaded(void)
{
    sng_status = 2;
}

// Where the CD reads effects.
unsigned char *sd_se_load_buf(void)
{
    return se_header;
}

void sd_se_load_clear(void)
{
    se_load_code = 0;
}

// Where the CD reads a wave bank. The write to address 1 stops the game when one is still loading.
unsigned char *LoadInit(void)
{
    if (wave_state) {
        printf("LoadInit %d\n", wave_state);
        *(int *)1 = 0;
    }
    wave_state = 1;
    return CDLOAD_BUF;
}

// The bank's header: the tone table's offset and size, then the samples' SPU offset and size. 0 until the CD has
// brought in the whole tone table.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int sd_wave_load_start(unsigned char *end)
{
    unsigned int offset;
    unsigned int size;
    unsigned char *dst;

    sd_drum_base = 'N';
    offset = CDLOAD_BUF[0] << 24 | CDLOAD_BUF[1] << 16 | CDLOAD_BUF[2] << 8 | CDLOAD_BUF[3];
    size = CDLOAD_BUF[4] << 24 | CDLOAD_BUF[5] << 16 | CDLOAD_BUF[6] << 8 | CDLOAD_BUF[7];
    dst = wave_header + offset;
    wave_src = CDLOAD_BUF + 16;
    if (wave_src + size >= end) {
        return 0;
    }
    memcpy(dst, wave_src, size);
    wave_src += size;
    wave_spu_pos = wave_src[0] << 24;
    wave_spu_pos |= wave_src[1] << 16;
    wave_spu_pos |= wave_src[2] << 8;
    wave_spu_pos |= wave_src[3];
    wave_left = wave_src[4] << 24;
    wave_left |= wave_src[5] << 16;
    wave_left |= wave_src[6] << 8;
    wave_left |= wave_src[7];
    wave_src += 16;
    if (end - 32 - CDLOAD_BUF - size < wave_left) {
        wave_size = end - 32 - CDLOAD_BUF - size;
    } else {
        wave_size = wave_left;
    }
    wave_left -= wave_size;
    wave_code_loaded = wave_code;
    if (!SpuIsTransferCompleted(0)) {
        printf("$");
    }
    SpuSetTransferStartAddr(spu_wave_start_ptr + wave_spu_pos);
    SpuWrite(wave_src, wave_size);
    wave_spu_pos += wave_size;
    wave_src += wave_size;
    return 1;
}

// Each part the CD reads, given where it ended; returns where the next goes (the buffer's start again past 96 KB).
unsigned char *sd_wave_load_feed(unsigned char *end)
{
    if (wave_state != 1 && !wave_left) {
        wave_state = 0;
        return end;
    }
    switch (wave_state) {
    case 1:
        if (sd_wave_load_start(end)) {
            wave_state = 3;
        }
        break;
    case 2:
        break;
    case 3:
        if (wave_src == CDLOAD_BUF + 0x18000) {
            wave_src = CDLOAD_BUF;
        } else if (wave_src > CDLOAD_BUF + 0x18000) {
            printf("!!! SD WAV LOAD BUF OVER !!!\n");
            *(int *)1 = 0;
        }
        if (wave_src > end) {
            wave_size = CDLOAD_BUF + 0x18000 - wave_src;
        } else {
            wave_size = end - wave_src;
        }
        wave_left -= wave_size;
        SpuSetTransferStartAddr(spu_wave_start_ptr + wave_spu_pos);
        SpuWrite(wave_src, wave_size);
        wave_spu_pos += wave_size;
        wave_src += wave_size;
        break;
    }
    if (end >= CDLOAD_BUF + 0x18000) {
        end = CDLOAD_BUF;
    }
    return end;
}

void sd_wave_load_end(void)
{
    if (wave_left) {
        if (wave_src == CDLOAD_BUF + 0x18000) {
            wave_src = CDLOAD_BUF;
        }
        SpuSetTransferStartAddr(spu_wave_start_ptr + wave_spu_pos);
        SpuWrite(wave_src, wave_left);
        wave_spu_pos += wave_left;
        wave_src += wave_left;
    }
    wave_state = 0;
    if (wave_left) {
        printf("unload %d\n", wave_left);
    }
}

// The next queued song code: 0x1FFFF01 pause, 02 resume, 03 to 05 fade in, 06 to 09 fade out and pause, 0A to 0D fade
// out and stop, 10 Kaihi, 20 and 21 Syukan on and off, FF stop, 0x1000001 to 08 play that song of the data, any other a
// song file to load. Then the song's tracks and the effects' (an effect asked for starts in its slot).
void sd_tick(void)
{
    int code;
    int i;

    if (sd_sng_code_buf[sd_code_read]) {
        code = sd_sng_code_buf[sd_code_read];
        sd_sng_code_buf[sd_code_read] = 0;
        sd_code_read = (sd_code_read + 1) & 0xF;
        printf("SngCode=%x\n", code);
    } else {
        code = 0;
    }
    if (code) {
        switch (code) {
        case 0x01FFFF01:
            sng_paused = 1;
            sd_pause_on();
            printf("SongPauseOn\n");
            break;
        case 0x01FFFF02:
            sd_pause_off();
            sng_paused = 0;
            printf("SongPauseOff\n");
            break;
        case 0x01FFFF03:
        case 0x01FFFF04:
        case 0x01FFFF05:
            if (sng_code != -1) {
                sng_fade_out = 0;
                if (sng_status < 3) {
                    sng_fadein_code = code;
                } else {
                    sd_sng_fadein(code);
                }
                sng_kaihi = 0;
                sng_kaihi_cut = 0;
            }
            printf("SongFadein\n");
            break;
        case 0x01FFFF06:
        case 0x01FFFF07:
        case 0x01FFFF08:
        case 0x01FFFF09:
            sd_sng_fadeout_pause(code);
            printf("SongFadeout&Pause\n");
            break;
        case 0x01FFFF0A:
        case 0x01FFFF0B:
        case 0x01FFFF0C:
        case 0x01FFFF0D:
            sd_sng_fadeout_stop(code);
            printf("SongFadeout&Stop\n");
            break;
        case 0x01FFFF10:
            sd_sng_kaihi();
            printf("SongKaihiMode\n");
            break;
        case 0x01FFFF20:
            sng_syukan = 1;
            printf("SongSyukanMode On\n");
            break;
        case 0x01FFFF21:
            sng_syukan = 0;
            printf("SongSyukanMode Off\n");
            break;
        case 0x01FFFFFF:
            sng_code = 0;
            sd_sng_off();
            printf("SongStop\n");
            break;
        case 0x01000001:
        case 0x01000002:
        case 0x01000003:
        case 0x01000004:
        case 0x01000005:
        case 0x01000006:
        case 0x01000007:
        case 0x01000008:
            if (sng_code != code) {
                if (sng_status >= 2) {
                    if (sng_data[0] < (code & 0xF)) {
                        printf("ERROR:SNG PLAY CODE(%x/%x)\n", code, sng_data[0]);
                    } else {
                        sng_status = 2;
                        if (sng_code == -1) {
                            for (i = 0; i < 13; i++) {
                                sng_fade_step[i] = 0;
                                sng_fade_level[i] = 0;
                                sng_track_volume[i] = 0;
                            }
                            sng_faded = 0;
                        }
                        sng_code = code;
                        sd_sng_off();
                        sng_paused = 0;
                        sng_kaihi = 0;
                        sng_kaihi_cut = 0;
                    }
                } else {
                    printf("sng_status=%x\n", sng_status);
                }
            } else {
                printf("SameSongHasAlreadyPlayed\n");
            }
            break;
        default:
            if (sng_load_code != code) {
                sng_load_code = code;
                sng_code = 0;
                sng_status = 1;
                sd_sng_off();
                mts_wup_tsk(5);
            }
            break;
        }
    }
    switch (sng_status) {
    case 2:
        if (sng_code) {
            if (sng_code != -1) {
                sd_sng_tracks(sng_code);
                sd_sng_start_fade();
                sng_status = 3;
            }
        }
        break;
    case 3:
        sd_sng_fade_tick();
        sd_sng_kaihi_tick();
        for (sd_track_no = 0; sd_track_no < 13; sd_track_no++) {
            sd_track_bit = sd_voice_bits[sd_track_no];
            if (!(sd_tracks_done & sd_track_bit)) {
                sd_cur_track = &sd_tracks[sd_track_no];
                if (!sd_cur_track->mptr) {
                    sd_tracks_done |= sd_track_bit;
                } else {
                    sd_mptr = sd_cur_track->mptr;
                    if (sd_track_tick()) {
                        sd_tracks_done |= sd_track_bit;
                        sd_cur_track->mptr = 0;
                    } else {
                        sd_cur_track->mptr = sd_mptr;
                    }
                }
            }
        }
        if ((sd_tracks_done & 0x1FFF) == 0x1FFF) {
            sng_status = 4;
        }
        break;
    case 4:
        sd_sng_off();
        sng_code = 0;
        sng_status = 2;
        break;
    }
    for (sd_track_no = 13; sd_track_no < 21; sd_track_no++) {
        if (se_tracks < 2 && se_request[sd_track_no - 13].code) {
            sd_se_off(sd_track_no - 13);
            se_adrs_set(sd_track_no - 13);
        } else {
            sd_track_bit = sd_voice_bits[sd_track_no];
            if (!(sd_tracks_done & sd_track_bit)) {
                sd_cur_track = &sd_tracks[sd_track_no];
                if (!sd_cur_track->mptr) {
                    sd_tracks_done |= sd_track_bit;
                } else {
                    sd_mptr = sd_cur_track->mptr;
                    if (sd_track_tick()) {
                        sd_tracks_done |= sd_track_bit;
                        sd_cur_track->mptr = 0;
                    } else {
                        sd_cur_track->mptr = sd_mptr;
                    }
                }
            }
        }
    }
    if (sd_loop_exit >= 2) {
        sd_loop_exit = 0;
    }
    sd_voice_update();
}

// Codes 0x1FFFF03 to 05: in 100, 300 and 500 ticks.
__inline__ void sd_sng_fadein(unsigned int code)
{
    int i;

    switch (code) {
    case 0x01FFFF03:
        sng_fadein_step = 655;
        break;
    case 0x01FFFF04:
        sng_fadein_step = 218;
        break;
    case 0x01FFFF05:
        sng_fadein_step = 131;
        break;
    }
    if (!sng_fadein_step) {
        sng_fadein_step = 1;
    }
    for (i = 0; i < 13; i++) {
        sng_fade_step[i] = 0;
    }
    sng_faded = 0;
}

// Codes 0x1FFFF06 to 09: in 50, 100, 300 and 500 ticks.
int sd_sng_fadeout_pause(unsigned int code)
{
    int i;
    int step;

    if (sng_status && sng_faded != 0x1FFF) {
        switch (code) {
        case 0x01FFFF06:
            step = 1310;
            break;
        case 0x01FFFF07:
            step = 655;
            break;
        case 0x01FFFF08:
            step = 218;
            break;
        case 0x01FFFF09:
            step = 131;
            break;
        }
        if (!step) {
            step = 1;
        }
        for (i = 0; i < 13; i++) {
            if (!((sng_faded >> i) & 1)) {
                sng_fade_step[i] = step;
            }
        }
        sng_fadein_step = 0;
        return 0;
    }
    return -1;
}

// Codes 0x1FFFF0A to 0D: in 50, 100, 300 and 500 ticks.
int sd_sng_fadeout_stop(unsigned int code)
{
    int i;
    int step;

    if (sng_status && (sng_faded != 0x1FFF || sng_fadein_step)) {
        switch (code) {
        case 0x01FFFF0A:
            step = 1310;
            break;
        case 0x01FFFF0B:
            step = 655;
            break;
        case 0x01FFFF0C:
            step = 218;
            break;
        case 0x01FFFF0D:
            step = 131;
            break;
        }
        if (!step) {
            step = 1;
        }
        for (i = 0; i < 13; i++) {
            if (!((sng_faded >> i) & 1)) {
                sng_fade_step[i] = step;
            }
        }
        sng_fadein_step = 0;
        sng_code = -1;
        printf("SNG FADEOUT START(status=%x)\n", sng_status);
        return 0;
    }
    printf("SNG FADEOUT CANCELED(status=%x)\n", sng_status);
    return -1;
}

// Tracks 2 and 3 faded out (43 a tick) and 4 to 12 not yet faded (81); 0 and 1 play on.
int sd_sng_kaihi(void)
{
    int i;

    if (sng_status && sng_faded != 0x1FFF) {
        sng_fade_step[2] = 43;
        sng_fade_step[3] = 43;
        for (i = 4; i < 13; i++) {
            if (!((sng_faded >> i) & 1)) {
                sng_fade_step[i] = 81;
            }
        }
        sng_fadein_step = 0;
        sng_kaihi = 1;
        return 0;
    }
    return -1;
}

void sd_sng_start_fade(void)
{
    int i;

    if (!sng_fadein_code) {
        sng_fadein_step = 0;
        for (i = 0; i < 13; i++) {
            sng_fade_step[i] = 0;
        }
        for (i = 0; i < 13; i++) {
            sng_fade_level[i] = 0;
        }
    } else {
        switch (sng_fadein_code) {
        case 0x01FFFF03:
        case 0x01FFFF04:
        case 0x01FFFF05:
            sd_sng_fadein(sng_fadein_code);
            for (i = 0; i < 13; i++) {
                sng_fade_level[i] = 0x10000;
            }
            sng_fadein_code = 0;
            break;
        }
    }
    sng_faded = 0;
    sng_fade_out = 0;
}

// The fades (each track's level, 0x10000 silent), the stream's turn down of the song (to 0x6000) and the Syukan mode's
// (to 0x5000): each track's volume from the largest.
void sd_sng_fade_tick(void)
{
    int unused[16];
    int i;
    int any;
    int all;
    unsigned int max;
    unsigned int v;
    unsigned int vol;

    any = 0;
    all = 0;
    if (sng_status < 3) {
        return;
    }
    for (i = 0; i < 13; i++) {
        any |= sng_fade_step[i];
    }
    if (any) {
        for (i = 0; i < 13; i++) {
            if (sng_fade_step[i]) {
                sng_fade_level[i] += sng_fade_step[i];
                if (sng_fade_level[i] > 0xFFFF) {
                    sng_faded |= 1 << i;
                    sng_fade_level[i] = 0x10000;
                    sng_fade_step[i] = 0;
                }
                if (sng_faded == 0x1FFF) {
                    if (sng_code == -1) {
                        sng_status = 4;
                    } else {
                        sng_fade_out = 1;
                    }
                } else {
                    sng_fade_out = 0;
                }
            }
        }
    } else {
        if (str_cut_song && str_status) {
            if (sng_str_cut < 0x6000) {
                sng_str_cut += 245;
                if (sng_str_cut > 0x6000) {
                    sng_str_cut = 0x6000;
                }
            }
        } else if (sng_str_cut) {
            sng_str_cut -= 245;
            if (sng_str_cut < 0) {
                sng_str_cut = 0;
            }
        }
        if (sng_fadein_step) {
            for (i = 0; i < 13; i++) {
                if (sng_fade_level[i] <= sng_fadein_step) {
                    sng_fade_level[i] = 0;
                } else {
                    sng_fade_level[i] -= sng_fadein_step;
                }
                all |= sng_fade_level[i];
            }
            if (!all) {
                sng_fadein_step = 0;
            }
        }
    }
    if (sng_syukan) {
        if (sng_syukan_cut < 0x5000) {
            sng_syukan_cut += 204;
            if (sng_syukan_cut > 0x5000) {
                sng_syukan_cut = 0x5000;
            }
        }
    } else if (sng_syukan_cut) {
        sng_syukan_cut -= 204;
        if (sng_syukan_cut < 0) {
            sng_syukan_cut = 0;
        }
    }
    if (sng_syukan_cut >= sng_str_cut) {
        max = sng_syukan_cut;
    } else {
        max = sng_str_cut;
    }
    for (i = 0; i < 13; i++) {
        vol = 0x10000;
        if (max < sng_fade_level[i]) {
            v = sng_fade_level[i];
        } else {
            v = max;
        }
        if (v > vol) {
            vol = 0;
        } else {
            vol -= v;
        }
        sng_track_volume[i] = vol;
    }
}

// The Kaihi mode's tempo cut up by 1 a tick to 256, and down by 16 once it is off.
void sd_sng_kaihi_tick(void)
{
    if (sng_kaihi) {
        if (sng_kaihi_cut < 256) {
            sng_kaihi_cut++;
        }
    } else if (sng_kaihi_cut) {
        if (sng_kaihi_cut < 17) {
            sng_kaihi_cut = 0;
        } else {
            sng_kaihi_cut -= 16;
        }
    }
}

// The development PC's file functions are empty here (-1): always fails.
int LoadSngData(void)
{
    sng_fp = sd_file_open(sng_load_code, 3);
    if (sng_fp < 0) {
        sng_fp = 0;
        printf("LoadSngData:File Open Error(%x)\n", sng_load_code);
        sng_load_code = 0;
        return -1;
    }
    sd_file_read(sng_fp, sng_data, 16384);
    sd_file_close(sng_fp, 3);
    sng_fp = 0;
    printf("CompletedLoadSong(%x)\n", sng_load_code);
    return 0;
}

void sd_tracks_init(void)
{
    for (sd_track_no = 0; sd_track_no < 21; sd_track_no++) {
        sd_cur_track = &sd_tracks[sd_track_no];
        sd_cur_track->mptr = 0;
        sd_cur_track->segno = 0;
        sd_cur_track->loop2_start = 0;
        sd_cur_track->loop1_start = 0;
        sd_track_init(sd_cur_track);
    }
    sd_keys_on = 0;
    sd_keys_off = 0;
    sng_code = 0;
    sng_load_code = 0;
}

// Each track's offset in the song data, by the code's number; a track with none is done.
void sd_sng_tracks(unsigned int code)
{
    int i;
    int ofs;
    int addr;

    ofs = sng_data[(code & 0xF) * 4 + 1] << 8;
    ofs += sng_data[(code & 0xF) * 4];
    sd_tracks_done &= ~0x1FFF;
    for (i = 0; i < 13; i++) {
        addr = sng_data[ofs + i * 4 + 2] << 16;
        addr += sng_data[ofs + i * 4 + 1] << 8;
        addr += sng_data[ofs + i * 4];
        if (addr) {
            sd_tracks[i].mptr = sng_data + addr;
            sd_track_init(&sd_tracks[i]);
        } else {
            sd_tracks_done |= 1 << i;
        }
    }
    sd_keys_on &= ~0x1FFF;
}

// The effect asked for in slot n made the one playing; the code's bits 8-13 give its volume and bits 16-21 its pan (0
// the middle).
void se_adrs_set(int n)
{
    unsigned int code;
    unsigned char pri;
    unsigned char kind;
    unsigned char chr;
    unsigned char *addr;

    code = se_request[n].code;
    pri = se_request[n].pri;
    kind = se_request[n].kind;
    chr = se_request[n].chr;
    addr = se_request[n].addr;
    se_request[n].code = 0;
    se_request[n].pri = 0;
    se_request[n].chr = 0;
    se_playing[n].code = code;
    se_playing[n].pri = pri;
    se_playing[n].kind = kind;
    se_playing[n].chr = chr;
    se_playing[n].addr = addr;
    sd_track_init(&sd_tracks[n + 13]);
    se_volume[n] = (se_playing[n].code & 0x3F00) << 1;
    sd_tracks_done &= ~(1 << (n + 13));
    sd_keys_on &= ~(1 << (n + 13));
    se_pan[n] = ((se_playing[n].code >> 16) + 32) & 0x3F;
    sd_keys_off &= ~(1 << (n + 13));
    sd_tracks[n + 13].mptr = se_playing[n].addr;
    if (se_playing[n].kind) {
        if (sd_reverb_mode) {
            sd_reverb_on |= sd_voice_bits[sd_track_no];
        } else {
            sd_reverb_off |= sd_voice_bits[sd_track_no];
        }
    }
}

void sd_track_init(sd_track *t)
{
    t->note_left = 1;
    t->volume = 127;
    t->velocity = 127;
    t->pan_fine = 2560;
    t->pan = 10;
    t->tempo_tick = 1;
    t->rnd_mask = 0;
    t->gate_left = 0;
    t->length = 0;
    t->gate = 0;
    t->loop1_count = 0;
    t->loop2_count = 0;
    t->loop1_vol = 0;
    t->loop2_vol = 0;
    t->loop1_pitch = 0;
    t->loop2_pitch = 0;
    t->vol_move = 0;
    t->f55 = 0;
    t->pan_own = 0;
    t->porta_mode = 0;
    t->porta_time = 0;
    t->vib_now = 0;
    t->vib_depth = 0;
    t->trm_depth = 0;
    t->tone = 0;
    t->transpose = 0;
    t->decvol = 0;
    t->detune = 0;
    t->tempo = 255;
    t->tempo_move = 0;
}

// 1 when the track ends. The Kaihi mode slows the song's tracks.
int sd_track_tick(void)
{
    int x;

    sd_key_on_req = 0;
    sd_cur_track->tempo_tick += sd_cur_track->tempo;
    if (sd_track_no < 13 && sng_kaihi_cut) {
        x = sng_kaihi_cut >> 5;
        if (x < sd_cur_track->tempo) {
            sd_cur_track->tempo_tick -= x;
        }
    }
    if (sd_cur_track->tempo_tick >= 256) {
        sd_cur_track->tempo_tick &= 0xFF;
        sd_cur_track->note_left--;
        if (!sd_cur_track->note_left) {
            if (sd_track_read()) {
                sd_key_off_track();
                return 1;
            }
        } else {
            sd_track_step();
        }
        sd_tempo_tick();
        sd_porta_next();
        sd_volume_tick();
    } else {
        sd_track_between();
    }
    if (sd_key_on_req) {
        sd_key_on_track();
    }
    return 0;
}

// Commands done up to a note, rest (0xF2) or tie (0xF3); 1 at the end (0 or 0xFF) or after 255 commands. Each is 4
// bytes, the command last.
int sd_track_read(void)
{
    int more;
    int n;

    n = 0;
    more = 1;
    do {
        n++;
        if (n == 256) {
            return 1;
        }
        sd_cmd = sd_mptr[3];
        if (!sd_cmd) {
            return 1;
        }
        sd_arg1 = sd_mptr[2];
        sd_arg2 = sd_mptr[1];
        sd_arg3 = sd_mptr[0];
        sd_mptr += 4;
        if (sd_cmd >= 128) {
            sd_cmd_table[sd_cmd - 128]();
            if (sd_cmd == 242 || sd_cmd == 243 || sd_cmd == 255) {
                more = 0;
                if (sd_cmd == 255) {
                    return 1;
                }
            }
        } else {
            if (sd_cur_track->gate < 100 && sd_arg3) {
                sd_key_on_req = 1;
            }
            sd_cur_track->tie = 0;
            more = 0;
            sd_note_set();
        }
    } while (more);
    return 0;
}

void sd_note_set(void)
{
    int n;

    sd_cur_track->length = sd_arg1;
    sd_cur_track->gate = sd_arg2;
    sd_cur_track->velocity = sd_arg3 & 0x7F;
    sd_note_on();
    sd_cur_track->note_left = sd_cur_track->length;
    n = sd_cur_track->gate * sd_cur_track->note_left / 100;
    if (!n) {
        n = 1;
    }
    sd_cur_track->gate_left = n;
}

void sd_release_set(void)
{
    sd_voices[sd_track_no].rr = sd_cur_track->rr;
    sd_voices[sd_track_no].r_set = 1;
}

// Notes from 72 are drums (sd_drum_set), played as note 36.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void sd_note_on(void)
{
    int note;
    int old;

    if (sd_cmd >= 72) {
        sd_drum_set(sd_cmd);
        note = 36;
    } else {
        note = sd_cmd;
    }
    note = ((note + sd_cur_track->transpose) << 8) + sd_cur_track->detune + sd_cur_track->loop1_pitch +
        sd_cur_track->loop2_pitch;
    while (note >= 0x6000) {
        note -= 0x6000;
    }
    old = sd_cur_track->pitch;
    sd_cur_track->pitch = note;
    sd_cur_track->vib_count = sd_cur_track->vib_fade_count = 0;
    sd_cur_track->vib_tick = sd_cur_track->vib_phase = 0;
    sd_cur_track->vib_now = sd_cur_track->trm_phase = sd_cur_track->trm_count = 0;
    sd_voices[sd_track_no].rr = sd_cur_track->rr;
    sd_voices[sd_track_no].r_set = 1;
    sd_cur_track->porta_left = sd_cur_track->porta_time;
    if (sd_cur_track->porta_left) {
        sd_cur_track->porta_wait = sd_cur_track->porta_delay;
        if (!sd_cur_track->porta_mode) {
            old = sd_cur_track->pitch;
            if (sd_cur_track->porta_ofs >= 0x7F01) {
                sd_cur_track->pitch = old + (0x10000 - (sd_cur_track->porta_ofs & 0xFFFF));
            } else {
                sd_cur_track->pitch = old - sd_cur_track->porta_ofs;
            }
            sd_porta_set(old);
        } else {
            sd_cur_track->porta_target = sd_cur_track->pitch;
            sd_cur_track->pitch = old;
        }
    }
    sd_pitch_out(sd_cur_track->pitch);
}

// A slide to target over porta_left ticks at this tempo.
__inline__ void sd_porta_set(int target)
{
    unsigned int step;

    if (sd_cur_track->porta_left) {
        step = sd_cur_track->porta_left << 8;
        step /= sd_cur_track->tempo;
        if (target < 0) {
            target = 0;
        } else if (target >= 0x6000) {
            target = 0x5FFF;
        }
        sd_cur_track->porta_target = target;
        target -= sd_cur_track->pitch;
        if (target < 0) {
            target = (unsigned int)-target / step;
            sd_cur_track->porta_step = -target;
        } else {
            sd_cur_track->porta_step = (unsigned int)target / step;
        }
    }
}

void sd_volume_tick(void)
{
    unsigned int v;
    int x;

    if (sd_cur_track->vol_move) {
        if (!--sd_cur_track->vol_move) {
            sd_cur_track->volume = sd_cur_track->vol_target << 8;
        } else {
            sd_cur_track->volume += sd_cur_track->vol_step;
        }
    }
    if (sd_cur_track->velocity) {
        if (sd_cur_track->trm_depth) {
            if (sd_cur_track->trm_delay == sd_cur_track->trm_count) {
                sd_cur_track->trm_phase += sd_cur_track->trm_rate;
                x = (signed char)sd_cur_track->trm_phase;
                if (x < 0) {
                    v = sd_cur_track->trm_depth * -x;
                } else if (x == 0) {
                    v = 1;
                } else {
                    v = sd_cur_track->trm_depth * x;
                }
            } else {
                sd_cur_track->trm_count++;
                v = 0;
            }
        } else {
            v = 0;
        }
        sd_volume_set(v >> 8);
    }
    sd_pan_tick();
}

void sd_pan_tick(void)
{
    if (sd_cur_track->pan_move) {
        if (!--sd_cur_track->pan_move) {
            sd_cur_track->pan_fine = sd_cur_track->pan_target;
        } else {
            sd_cur_track->pan_fine += sd_cur_track->pan_step;
        }
        sd_cur_track->pan = sd_cur_track->pan_fine >> 8;
    }
}

void sd_release_fast(void)
{
    if (sd_cur_track->rr >= 8) {
        sd_voices[sd_track_no].rr = 7;
        sd_voices[sd_track_no].r_set = 1;
    }
}

// A tick that starts no note: the key off at the gate's end (a fast release first for a tone of slow release), the
// slide, the vibrato and the random pitch.
void sd_track_step(void)
{
    int changed;
    int ofs;
    int n;

    if (sd_cur_track->gate < 100 && sd_cur_track->note_left == 1 && sd_cur_track->rr >= 8) {
        sd_voices[sd_track_no].rr = 7;
        sd_voices[sd_track_no].r_set = 1;
    }
    if (sd_cur_track->gate_left) {
        sd_cur_track->gate_left--;
        if (!sd_cur_track->gate_left) {
            sd_key_off_track();
        }
    }
    changed = 0;
    if (sd_cur_track->porta_left) {
        if (sd_cur_track->porta_wait) {
            sd_cur_track->porta_wait--;
        } else {
            if (!sd_cur_track->porta_mode) {
                if (!--sd_cur_track->porta_left) {
                    sd_cur_track->pitch = sd_cur_track->porta_target;
                } else {
                    sd_cur_track->pitch += sd_cur_track->porta_step;
                }
            } else {
                sd_porta_step();
            }
            changed = 1;
        }
    }
    ofs = 0;
    if (sd_cur_track->vib_depth) {
        if (sd_cur_track->vib_count != sd_cur_track->vib_delay) {
            sd_cur_track->vib_count++;
        } else {
            if (sd_cur_track->vib_fade_count == sd_cur_track->vib_fade) {
                sd_cur_track->vib_now = sd_cur_track->vib_depth;
            } else {
                if (sd_cur_track->vib_fade_count) {
                    sd_cur_track->vib_now += sd_cur_track->vib_fade_step;
                } else {
                    sd_cur_track->vib_now = sd_cur_track->vib_fade_step;
                }
                sd_cur_track->vib_fade_count++;
            }
            sd_cur_track->vib_tick += sd_cur_track->vib_rate;
            if (sd_cur_track->vib_tick >= 256) {
                sd_cur_track->vib_tick &= 0xFF;
                ofs = sd_vibrato();
                changed = 1;
            }
        }
    }
    n = sd_random();
    if (n) {
        ofs += n;
        changed = 1;
    }
    if (changed) {
        sd_pitch_out(sd_cur_track->pitch + ofs);
    }
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
__inline__ void sd_porta_step(void)
{
    int d;

    d = sd_cur_track->porta_target - sd_cur_track->pitch;
    if (d < 0) {
        d = -d;
        d = (d >> 8) * sd_cur_track->porta_time + ((unsigned int)((d & 0xFF) * sd_cur_track->porta_time) >> 8);
        if (!d) {
            d = 1;
        }
        d = -d;
    } else if (!d) {
        sd_cur_track->porta_left = 0;
    } else {
        d = (d >> 8) * sd_cur_track->porta_time + ((unsigned int)((d & 0xFF) * sd_cur_track->porta_time) >> 8);
        if (!d) {
            d = 1;
        }
    }
    sd_cur_track->pitch += d;
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
__inline__ int sd_vibrato(void)
{
    int r;
    unsigned int v;

    sd_cur_track->vib_phase += sd_cur_track->vib_step;
    sd_cur_track->vib_phase &= 0x3F;
    v = sd_vibrato_table[sd_cur_track->vib_phase & 0x1F];
    if (sd_cur_track->vib_now <= 0x7FFF) {
        r = (sd_cur_track->vib_now >> 7 & 0xFE) * v >> 8;
    } else {
        r = ((sd_cur_track->vib_now >> 8 & 0x7F) + 2) * v >> 1;
    }
    if (sd_cur_track->vib_phase >= 32) {
        r = -r;
    }
    return r;
}

__inline__ int sd_vibrato_tri(int x)
{
    signed char v;
    int r;

    if ((signed char)x < 0) {
        v = -x * 2;
        if (v < 0) {
            v = -v;
        }
        r = (sd_cur_track->vib_now >> 8 & 0xFF) * ((unsigned char)v >> 2);
        r = -r;
    } else {
        v = x * 2;
        if (v < 0) {
            v = -v;
        }
        r = (sd_cur_track->vib_now >> 8 & 0xFF) * ((unsigned char)v >> 2);
    }
    if (sd_cur_track->vib_depth <= 0x7FFF) {
        r >>= 2;
    }
    return r;
}

// A slide command (0xE4) next, while no slide runs, taken at once: wait, ticks and note.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void sd_porta_next(void)
{
    int n;

    if (!sd_cur_track->porta_left) {
        sd_cmd = sd_mptr[3];
        if (sd_cmd == 228) {
            sd_cur_track->porta_wait = sd_mptr[2];
            sd_cur_track->porta_left = sd_mptr[1];
            n = sd_mptr[0];
            sd_mptr += 4;
            sd_porta_set(((n + sd_cur_track->transpose) << 8) + sd_cur_track->detune);
        }
    }
}

// The ticks between steps (tempo_tick under 256): tremolo, slide, vibrato and random pitch.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void sd_track_between(void)
{
    int pitch;
    int changed;
    unsigned int v;
    int x;
    int n;

    if (sd_cur_track->velocity && sd_cur_track->trm_depth && sd_cur_track->trm_delay == sd_cur_track->trm_count) {
        sd_cur_track->trm_phase += (unsigned int)(sd_cur_track->trm_rate * (sd_cur_track->tempo_tick & 0xFF)) >> 8;
        x = (signed char)sd_cur_track->trm_phase;
        if (x < 0) {
            v = sd_cur_track->trm_depth * -x;
        } else if (x == 0) {
            v = 1;
        } else {
            v = sd_cur_track->trm_depth * x;
        }
        sd_volume_set(v >> 8);
    }
    pitch = sd_cur_track->pitch;
    changed = 0;
    if (sd_cur_track->porta_left && !sd_cur_track->porta_wait) {
        changed = 1;
        if (!sd_cur_track->porta_mode) {
            sd_cur_track->pitch = pitch + sd_cur_track->porta_step;
        } else {
            sd_porta_step();
        }
        pitch = sd_cur_track->pitch;
    }
    if (sd_cur_track->vib_now && sd_cur_track->vib_delay == sd_cur_track->vib_count) {
        sd_cur_track->vib_tick += sd_cur_track->vib_rate;
        if (sd_cur_track->vib_tick >= 256) {
            sd_cur_track->vib_tick &= 0xFF;
            pitch += sd_vibrato();
            changed = 1;
        }
    }
    n = sd_random();
    if (n) {
        changed = 1;
        pitch += n;
    }
    if (changed) {
        sd_pitch_out(pitch);
    }
}

int sd_random(void)
{
    int unused[1];
    int r;

    r = 0;
    if (sd_cur_track->rnd_rate) {
        sd_cur_track->rnd_tick += sd_cur_track->rnd_rate;
        if (sd_cur_track->rnd_tick > 256) {
            sd_cur_track->rnd_tick &= 0xFF;
            sd_cur_track->rnd_index = (sd_cur_track->rnd_index + 1) & 0x7F;
            r = sd_random_table[sd_cur_track->rnd_index + 1] << 8;
            r += sd_random_table[sd_cur_track->rnd_index];
            r &= sd_cur_track->rnd_mask;
        }
    }
    return r;
}

void sd_tempo_tick(void)
{
    if (sd_cur_track->tempo_move) {
        if (!--sd_cur_track->tempo_move) {
            sd_cur_track->tempo_fine = sd_cur_track->tempo_target << 8;
        } else {
            sd_cur_track->tempo_fine += sd_cur_track->tempo_step;
        }
        sd_cur_track->tempo = sd_cur_track->tempo_fine >> 8;
    }
}

void sd_volume_set(unsigned char n)
{
    int v;

    v = sd_cur_track->velocity;
    v -= n;
    v += sd_cur_track->loop1_vol;
    v += sd_cur_track->loop2_vol;
    if (v < 0) {
        v = 0;
    } else if (v >= 128) {
        v = 127;
    }
    sd_volume_out((unsigned char)((sd_cur_track->volume >> 8 & 0xFF) * v >> 8));
}

void sd_cmd_rest(void)
{
    sd_cur_track->tie = 1;
    sd_key_off_track();
    sd_cur_track->length = sd_arg1;
    sd_cur_track->gate = 0;
    sd_cur_track->velocity = 0;
    sd_cur_track->note_left = sd_cur_track->length;
    sd_cur_track->gate_left = 0;
}

void sd_cmd_tie(void)
{
    int n;

    sd_cur_track->tie = 1;
    sd_cur_track->length = sd_arg1;
    sd_cur_track->gate = sd_arg2;
    sd_cur_track->note_left = sd_cur_track->length;
    n = sd_cur_track->gate * sd_cur_track->note_left / 100;
    if (!n) {
        n = 1;
    }
    sd_cur_track->gate_left = n;
}

void sd_cmd_tone_d2(void)
{
    sd_cur_track->tone = sd_arg1;
    sd_key_off_track();
    sd_tone_set(sd_arg1);
}

void sd_cmd_tone_d3(void)
{
    sd_cur_track->tone = sd_arg1;
    sd_key_off_track();
    sd_tone_set(sd_arg1);
}

void sd_cmd_tone_d4(void)
{
    sd_cur_track->tone = sd_arg1;
    sd_key_off_track();
    sd_tone_set(sd_arg1);
}

void sd_cmd_f1(void)
{
}

void sd_cmd_pan(void)
{
    sd_cur_track->pan_own = sd_arg1;
    sd_cur_track->pan = sd_arg2 + 20;
    sd_cur_track->pan_fine = sd_cur_track->pan << 8;
    sd_cur_track->pan_move = 0;
}

void sd_cmd_pan_move(void)
{
    int target;
    int d;

    sd_cur_track->pan_move = sd_arg1;
    target = (sd_arg2 + 20) & 0xFF;
    sd_cur_track->pan_target = target << 8;
    d = target - sd_cur_track->pan;
    if (d < 0) {
        sd_cur_track->pan_step = -((-d << 8) / sd_arg1);
        if (sd_cur_track->pan_step < -2032) {
            sd_cur_track->pan_step = -2032;
        }
    } else {
        sd_cur_track->pan_step = (d << 8) / sd_arg1;
        if (sd_cur_track->pan_step > 2032) {
            sd_cur_track->pan_step = 2032;
        }
    }
}

void sd_cmd_vibrato(void)
{
    sd_cur_track->vib_delay = sd_arg1;
    sd_cur_track->vib_rate = sd_arg2;
    if (sd_cur_track->vib_rate < 64) {
        if (sd_cur_track->vib_rate < 32) {
            sd_cur_track->vib_step = 1;
            sd_cur_track->vib_rate <<= 3;
        } else {
            sd_cur_track->vib_step = 2;
            sd_cur_track->vib_rate <<= 2;
        }
    } else if (sd_cur_track->vib_rate < 128) {
        sd_cur_track->vib_step = 4;
        sd_cur_track->vib_rate <<= 1;
    } else if (sd_cur_track->vib_rate != 255) {
        sd_cur_track->vib_step = 8;
    } else {
        sd_cur_track->vib_step = 16;
    }
    sd_cur_track->vib_depth = sd_cur_track->vib_now = sd_arg3 << 8;
}

void sd_cmd_vibrato_fade(void)
{
    sd_cur_track->vib_fade = sd_arg1;
    sd_cur_track->vib_fade_step = sd_cur_track->vib_depth / sd_arg1;
}

void sd_cmd_random(void)
{
    sd_cur_track->rnd_rate = sd_arg1;
    sd_cur_track->rnd_mask = (sd_arg2 << 8) + sd_arg3;
    sd_cur_track->rnd_tick = 0;
    sd_cur_track->rnd_index = 0;
}

void sd_cmd_loop1(void)
{
    sd_cur_track->loop1_start = sd_mptr;
    sd_cur_track->loop1_count = 0;
    sd_cur_track->loop1_pitch = 0;
    sd_cur_track->loop1_vol = 0;
}

void sd_cmd_loop1_end(void)
{
    if (sd_loop_exit && !sd_arg1) {
        sd_loop_exit++;
        sd_cur_track->loop1_vol = 0;
        sd_cur_track->loop1_pitch = 0;
    } else if (++sd_cur_track->loop1_count != sd_arg1 || !sd_arg1) {
        sd_cur_track->loop1_vol += (signed char)sd_arg2;
        sd_cur_track->loop1_pitch += (signed char)sd_arg3 << 3;
        sd_mptr = sd_cur_track->loop1_start;
    } else {
        sd_cur_track->loop1_vol = 0;
        sd_cur_track->loop1_pitch = 0;
    }
}

void sd_cmd_loop2(void)
{
    sd_cur_track->loop2_start = sd_mptr;
    sd_cur_track->loop2_count = 0;
    sd_cur_track->loop2_pitch = 0;
    sd_cur_track->loop2_vol = 0;
}

void sd_cmd_loop2_end(void)
{
    if (++sd_cur_track->loop2_count != sd_arg1 || !sd_arg1) {
        sd_cur_track->loop2_vol += (signed char)sd_arg2;
        sd_cur_track->loop2_pitch += (signed char)sd_arg3 << 3;
        sd_mptr = sd_cur_track->loop2_start;
    }
}

void sd_cmd_segno(void)
{
    sd_cur_track->segno = sd_mptr;
}

void sd_cmd_dalsegno(void)
{
    if (sd_cur_track->segno) {
        sd_mptr = sd_cur_track->segno;
    } else {
        sd_cmd_end();
    }
}

void sd_cmd_tempo(void)
{
    sd_cur_track->tempo = sd_arg1;
}

// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void sd_cmd_tempo_move(void)
{
    int d;

    sd_cur_track->tempo_move = sd_arg1;
    sd_cur_track->tempo_target = sd_arg2;
    sd_cur_track->tempo_fine = sd_cur_track->tempo << 8;
    d = sd_cur_track->tempo_target - sd_cur_track->tempo;
    if (d < 0) {
        if (d < -127) {
            d = -127;
        }
        sd_cur_track->tempo_step = -((-d << 8) / sd_cur_track->tempo_move);
        if (sd_cur_track->tempo_step < -2032) {
            sd_cur_track->tempo_step = -2032;
        }
    } else {
        if (d >= 128) {
            d = 127;
        }
        sd_cur_track->tempo_step = (d << 8) / sd_cur_track->tempo_move;
        if (sd_cur_track->tempo_step > 2032) {
            sd_cur_track->tempo_step = 2032;
        }
    }
}

void sd_cmd_transpose(void)
{
    sd_cur_track->transpose = (signed char)sd_arg1;
}

// Not in the command table.
void sd_cmd_tremolo(void)
{
    sd_cur_track->trm_delay = sd_arg1;
    sd_cur_track->trm_rate = sd_arg2;
    sd_cur_track->trm_depth = sd_arg3;
}

void sd_cmd_volume(void)
{
    sd_cur_track->volume = sd_arg1 << 8;
    sd_cur_track->vol_move = 0;
}

void sd_cmd_volume_move(void)
{
    int d;

    sd_cur_track->vol_move = sd_arg1;
    sd_cur_track->vol_target = sd_arg2;
    d = sd_arg2 << 8;
    d -= sd_cur_track->volume;
    if (d < 0) {
        sd_cur_track->vol_step = -(-d / sd_cur_track->vol_move);
        if (sd_cur_track->vol_step < -2032) {
            sd_cur_track->vol_step = -2032;
        }
    } else {
        sd_cur_track->vol_step = d / sd_cur_track->vol_move;
        if (sd_cur_track->vol_step > 2032) {
            sd_cur_track->vol_step = 2032;
        }
    }
}

void sd_cmd_porta(void)
{
    sd_cur_track->porta_delay = 0;
    sd_cur_track->porta_time = sd_arg1;
    if (!sd_arg1) {
        sd_cur_track->porta_mode = 0;
    } else {
        sd_cur_track->porta_mode = 1;
    }
}

void sd_cmd_slide(void)
{
    sd_cur_track->porta_mode = 0;
    sd_cur_track->porta_delay = sd_arg1;
    sd_cur_track->porta_time = sd_arg2;
    sd_cur_track->porta_ofs = sd_arg3 << 8;
}

void sd_cmd_detune(void)
{
    sd_cur_track->detune = (signed char)sd_arg1 << 2;
}

// sd_porta_next takes 0xE4 when it follows a note.
void sd_cmd_e4(void)
{
}

void sd_cmd_f4(void)
{
}

void sd_cmd_f5(void)
{
}

// Only for an effect's track not of a placed kind (a placed kind's reverb follows sd_reverb_mode); the song's
// tracks keep the reverb sd_init gives their voices.
void sd_cmd_reverb_on(void)
{
    if (sd_track_no >= 13 && sd_track_no < 21 && !se_playing[sd_track_no - 13].kind) {
        sd_reverb_on |= sd_voice_bits[sd_track_no];
    }
}

void sd_cmd_reverb_off(void)
{
    if (sd_track_no >= 13 && sd_track_no < 21 && !se_playing[sd_track_no - 13].kind) {
        sd_reverb_off |= sd_voice_bits[sd_track_no];
    }
}

void sd_cmd_repeat(void)
{
    sd_cur_track->repeat_start = sd_mptr;
    sd_cur_track->repeat = 0;
}

void sd_cmd_repeat_end(void)
{
    switch (sd_cur_track->repeat) {
    case 0:
        sd_cur_track->repeat++;
        break;
    case 1:
        sd_cur_track->repeat++;
        sd_cur_track->repeat_end = sd_mptr;
        sd_mptr = sd_cur_track->repeat_start;
        break;
    case 2:
        sd_cur_track->repeat--;
        sd_mptr = sd_cur_track->repeat_end;
        break;
    }
}

void func_8008A390(void)
{
}

void sd_cmd_ads(void)
{
    sd_voices[sd_track_no].ar = ~sd_arg1 & 0x7F;
    sd_voices[sd_track_no].a_mode = 1;
    sd_voices[sd_track_no].sl = sd_arg3 & 0xF;
    sd_voices[sd_track_no].dr = ~sd_arg2 & 0xF;
    sd_voices[sd_track_no].ad_set = 1;
}

void sd_cmd_sr(void)
{
    sd_voices[sd_track_no].s_mode = 3;
    sd_voices[sd_track_no].sr = ~sd_arg1 & 0x7F;
    sd_voices[sd_track_no].s_set = 1;
}

void sd_cmd_rr(void)
{
    sd_voices[sd_track_no].r_mode = 3;
    sd_cur_track->rr = sd_voices[sd_track_no].rr = ~sd_arg1 & 0x1F;
    sd_voices[sd_track_no].r_set = 1;
}

void func_8008A4DC(void)
{
}

void func_8008A4E4(void)
{
}

void sd_cmd_end(void)
{
    sd_keys_off |= sd_track_bit;
}

void sd_cmd_none(void)
{
}

// The voices' changes since the last tick sent: keys off and reverb off first, keys on last.
void sd_voice_update(void)
{
    SpuVoiceAttr attr;
    int i;

    if (sd_keys_off) {
        SpuSetKey(0, sd_keys_off);
        sd_keys_off = 0;
    }
    if (sd_reverb_off) {
        SpuSetReverbVoice(0, sd_reverb_off);
        sd_reverb_off = 0;
    }
    for (i = 0; i < 21; i++) {
        attr.mask = 0;
        attr.voice = sd_voice_bits[i];
        if (sd_voices[i].vol_set) {
            attr.mask = 3;
            attr.volume.left = sd_voices[i].vol_l;
            attr.volume.right = sd_voices[i].vol_r;
            sd_voices[i].vol_set = 0;
        }
        if (sd_voices[i].pitch_set) {
            attr.mask |= 0x10;
            attr.pitch = sd_voices[i].pitch;
            sd_voices[i].pitch_set = 0;
        }
        if (sd_voices[i].addr_set) {
            attr.mask |= 0x80;
            attr.addr = sd_voices[i].addr + spu_wave_start_ptr;
            sd_voices[i].addr_set = 0;
        }
        if (sd_voices[i].ad_set) {
            attr.mask |= 0x1900;
            attr.a_mode = sd_voices[i].a_mode;
            attr.ar = sd_voices[i].ar;
            attr.dr = sd_voices[i].dr;
            sd_voices[i].ad_set = 0;
        }
        if (sd_voices[i].s_set) {
            attr.mask |= 0xA200;
            attr.s_mode = sd_voices[i].s_mode;
            attr.sr = sd_voices[i].sr;
            attr.sl = sd_voices[i].sl;
            sd_voices[i].s_set = 0;
        }
        if (sd_voices[i].r_set) {
            attr.mask |= 0x4400;
            attr.r_mode = sd_voices[i].r_mode;
            attr.rr = sd_voices[i].rr;
            sd_voices[i].r_set = 0;
        }
        if (attr.mask) {
            SpuSetVoiceAttr(&attr);
        }
    }
    if (sd_reverb_on) {
        SpuSetReverbVoice(1, sd_reverb_on);
        sd_reverb_on = 0;
    }
    if (sd_keys_on) {
        SpuSetKey(1, sd_keys_on);
        sd_keys_on = 0;
    }
}

// Voices 0 to 22 released fast and keyed off; the bit marked done each time round is the track sd_track_no's, not the
// voice's.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void sd_voice_all_off(void)
{
    int i;

    for (i = 0; i < 23; i++) {
        sd_voices[i].rr = 7;
        sd_tracks_done |= sd_voice_bits[sd_track_no];
        sd_voices[i].r_set = 1;
    }
    sd_keys_off = 0x7FFFFF;
}

void sd_sng_off(void)
{
    int i;

    for (i = 0; i < 13; i++) {
        sd_voices[i].rr = 7;
        sd_voices[i].r_set = 1;
    }
    sd_tracks_done |= 0x1FFF;
    sd_keys_off |= 0x1FFF;
}

void sd_se_off(int n)
{
    n += 13;
    sd_voices[n].r_set = 1;
    sd_voices[n].rr = 0;
    sd_tracks_done |= 1 << n;
    sd_keys_off |= 1 << n;
}

void sd_pause_on(void)
{
    SpuCommonAttr attr;

    attr.mask = 3;
    attr.mvol.left = 0;
    attr.mvol.right = 0;
    SpuSetCommonAttr(&attr);
}

void sd_pause_off(void)
{
    SpuCommonAttr attr;

    attr.mask = 3;
    attr.mvol.left = 0x3FFF;
    attr.mvol.right = 0x3FFF;
    SpuSetCommonAttr(&attr);
}

void sd_key_on_track(void)
{
    sd_keys_on |= sd_track_bit;
}

void sd_key_off_track(void)
{
    sd_keys_off |= sd_track_bit;
}

void sd_tone_set(unsigned char n)
{
    sd_voices[sd_track_no].addr = voice_tbl[n].addr;
    sd_voices[sd_track_no].addr_set = 1;
    sd_cur_track->sample_note = voice_tbl[n].note;
    sd_cur_track->sample_fine = voice_tbl[n].fine;
    if (voice_tbl[n].a_mode) {
        sd_voices[sd_track_no].a_mode = 5;
    } else {
        sd_voices[sd_track_no].a_mode = 1;
    }
    sd_voices[sd_track_no].ar = ~voice_tbl[n].ar & 0x7F;
    sd_voices[sd_track_no].dr = ~voice_tbl[n].dr & 0xF;
    sd_voices[sd_track_no].ad_set = 1;
    switch (voice_tbl[n].s_mode) {
    case 0:
        sd_voices[sd_track_no].s_mode = 3;
        break;
    case 1:
        sd_voices[sd_track_no].s_mode = 7;
        break;
    case 2:
        sd_voices[sd_track_no].s_mode = 1;
        break;
    default:
        sd_voices[sd_track_no].s_mode = 5;
        break;
    }
    sd_voices[sd_track_no].sr = ~voice_tbl[n].sr & 0x7F;
    sd_voices[sd_track_no].sl = voice_tbl[n].sl & 0xF;
    sd_voices[sd_track_no].s_set = 1;
    if (voice_tbl[n].r_mode) {
        sd_voices[sd_track_no].r_mode = 7;
    } else {
        sd_voices[sd_track_no].r_mode = 3;
    }
    sd_voices[sd_track_no].rr = sd_cur_track->rr = ~voice_tbl[n].rr & 0x1F;
    sd_voices[sd_track_no].r_set = 1;
    if (!sd_cur_track->pan_own) {
        sd_pan_set(voice_tbl[n].pan);
    }
    sd_cur_track->decvol = voice_tbl[n].decvol;
}

void sd_pan_set(unsigned char pan)
{
    if (!sd_cur_track->f55) {
        sd_cur_track->pan = pan * 2;
        sd_cur_track->pan_fine = pan << 9;
    }
}

// By the track's pan and the song's fades, or for an effect of a placed kind by its code's volume and pan. Mono puts
// the pan in the middle.
void sd_volume_out(unsigned int v)
{
    unsigned int pan;

    if (sd_track_no < 13 || !se_playing[sd_track_no - 13].kind) {
        if (v < sd_cur_track->decvol) {
            v = 0;
        } else {
            v -= sd_cur_track->decvol;
        }
        pan = sd_cur_track->pan_fine >> 8;
        if (pan > 40) {
            pan = 40;
        }
        if (sd_mono) {
            pan = 20;
        }
        if (sd_track_no < 13) {
            sd_voices[sd_track_no].vol_r = v * sd_pan_table[pan] * sng_track_volume[sd_track_no] >> 16;
            sd_voices[sd_track_no].vol_l = v * sd_pan_table[40 - pan] * sng_track_volume[sd_track_no] >> 16;
            sd_voices[sd_track_no].vol_set = 1;
        } else {
            sd_voices[sd_track_no].vol_r = v * sd_pan_table[pan];
            sd_voices[sd_track_no].vol_l = v * sd_pan_table[40 - pan];
            sd_voices[sd_track_no].vol_set = 1;
        }
    } else {
        if (v >= sd_cur_track->decvol) {
            v -= sd_cur_track->decvol;
        } else {
            v = 0;
        }
        v = v * se_volume[sd_track_no - 13] >> 16;
        pan = se_pan[sd_track_no - 13];
        if (sd_mono) {
            pan = 32;
        }
        sd_voices[sd_track_no].vol_r = v * se_pan_table[pan];
        sd_voices[sd_track_no].vol_l = v * se_pan_table[64 - pan];
        sd_voices[sd_track_no].vol_set = 1;
    }
}

// Between two notes of sd_pitch_table by the fine part; a difference with bit 15 set is taken as 201.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void sd_pitch_out(int pitch)
{
    unsigned int *p;
    int base;
    int diff;
    unsigned char fine;

    pitch += sd_cur_track->sample_fine;
    p = &sd_pitch_table[(sd_cur_track->sample_note + ((unsigned int)pitch >> 8)) & 0x7F];
    diff = p[1] - p[0];
    base = p[0];
    fine = pitch;
    if (diff & 0x8000) {
        diff = 201;
    }
    sd_voices[sd_track_no].pitch_set = 1;
    diff = ((diff & 0xFF) * fine >> 8) + ((unsigned int)diff >> 8 & 0xFF) * fine;
    diff += base;
    sd_voices[sd_track_no].pitch = diff;
}

// The tone n + sd_drum_base + 184 as a byte: with 'N', n + 6.
void sd_drum_set(unsigned char n)
{
    int x;

    x = sd_drum_base + 184;
    sd_tone_set(n + x);
}

int sd_task_active(void)
{
    if (sd_task_status & 0x80) {
        return 1;
    }
    return 0;
}

int sd_str_play(void)
{
    return str_status >= 5;
}

int sd_sng_play(void)
{
    return sng_status >= 3;
}

// The first effect playing whose priority is not 255.
int sd_se_play(void)
{
    int i;
    int keys;

    keys = sd_tracks_done >> 13;
    for (i = 0; i < 8; i++) {
        if (!(keys & 1) && se_playing[i].pri != 255) {
            return se_playing[i].code;
        }
        keys >>= 1;
    }
    return 0;
}

// The first effect playing of priority 255.
int sd_se_play2(void)
{
    int i;
    int keys;

    keys = sd_tracks_done >> 13;
    for (i = 0; i < 8; i++) {
        if (!(keys & 1) && se_playing[i].pri == 255) {
            return se_playing[i].code;
        }
        keys >>= 1;
    }
    return 0;
}

int sd_set_cli(int code, int b)
{
    sd_set(code);
    return 0;
}

void sd_set_path(char *path)
{
    strcpy(sd_path, path);
}

int sd_sng_code(void)
{
    if (sng_code == -1) {
        return 0;
    }
    if (sng_code) {
        return sng_code;
    }
    return 0;
}

void func_8008B2F4(void)
{
}

void sd_xa_on(void)
{
    SpuCommonAttr attr;

    attr.mask = 0x2C0;
    attr.cd.volume.left = 0x7FFF;
    attr.cd.volume.right = 0x7FFF;
    attr.cd.mix = 1;
    SpuSetCommonAttr(&attr);
    printf("***XA Sound Start***\n");
}

void sd_xa_off(void)
{
    SpuCommonAttr attr;

    attr.mask = 0x2C0;
    attr.cd.volume.left = 0;
    attr.cd.volume.right = 0;
    attr.cd.mix = 0;
    SpuSetCommonAttr(&attr);
    printf("***XA Sound Stop***\n");
}

// Each of the effect's tracks to a slot: one playing it with no request or asked for it (a single track), or of the
// same character; else a free one; else the lowest priority's, unless this one's is lower.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
int sd_se_set(unsigned int code)
{
    sd_se_slot req;
    int i;
    int keys;
    int n;
    unsigned int j;
    unsigned char *p;
    int best;
    int slot;
    int pri;
    int count;
    int chr;

    keys = sd_tracks_done >> 13;
    for (i = 0; i < 8; i++) {
        if (keys & 1) {
            se_playing[i].code = 0;
            se_playing[i].pri = 0;
            se_playing[i].chr = 0;
        }
        keys >>= 1;
    }
    req.code = code;
    n = code & 0xFF;
    if (n < 128) {
        se_tracks = se_table[n].count;
        req.chr = se_table[n].chr;
    } else {
        p = se_header + n * 16 - 2048;
        se_tracks = p[1];
        req.chr = p[3];
    }
    for (j = 0; j < se_tracks; j++) {
        if (n < 128) {
            req.pri = se_table[n].pri;
            req.kind = se_table[n].kind;
            req.addr = se_table[n].addr[j];
        } else {
            p = se_header + n * 16 - 2048;
            req.pri = p[0];
            req.kind = p[2];
            req.addr = se_data + *(int *)(p + j * 4 + 4);
        }
        best = 256;
        slot = 0;
        count = se_tracks;
        chr = req.chr;
        for (i = 0; i < 8; i++) {
            if (((se_playing[i].code & 0xFF) == n && !se_request[i].code)
                || (count == 1 && (se_request[i].code & 0xFF) == n)
                || (chr && (se_playing[i].chr == chr || se_request[i].chr == chr))) {
                best = 0;
                slot = i;
                break;
            }
        }
        if (slot != i) {
            for (i = 0; i < 8; i++) {
                if (!se_playing[i].code && !se_request[i].code) {
                    best = 0;
                    slot = i;
                    break;
                }
            }
            if (slot != i) {
                for (i = 0; i < 8; i++) {
                    if (!se_request[i].code) {
                        pri = se_playing[i].pri;
                    } else {
                        pri = se_request[i].pri;
                    }
                    if (pri <= best) {
                        best = pri;
                        slot = i;
                    }
                }
            }
        }
        if (req.pri >= best) {
            se_request[slot].pri = req.pri;
            se_request[slot].kind = req.kind;
            se_request[slot].chr = req.chr;
            req.chr = 0;
            se_request[slot].addr = req.addr;
            se_request[slot].code = req.code;
            if (req.pri == 255) {
                sd_loop_exit = 0;
            }
        }
    }
    se_tracks = 0;
    return 0;
}

// -1 when no stream plays.
int sd_str_pos(void)
{
    return str_pos;
}

// 0x00 an effect (its low byte), 0x01 a song code queued for sd_tick, 0x02 an effects file, 0xFE a wave bank, 0xE0 a
// stream (bit 0: its own reverb), 0xFF settings.
void sd_set(int code)
{
    if (sd_print_fg) {
        printf("SdCode=%x\n", code);
    }
    if (!(code & 0xFF000000)) {
        if (code & 0xFF) {
            sd_se_set(code);
        }
    } else if ((code & 0xFF000000) == 0x01000000) {
        if (!sd_sng_code_buf[sd_code_set]) {
            sd_sng_code_buf[sd_code_set] = code;
            sd_code_set = (sd_code_set + 1) & 0xF;
        } else {
            printf("***TooMuchBGMSoundCode(%x)***\n", code);
        }
    } else if ((code & 0xFF000000) == 0x02000000) {
        printf("SdCode=%x\n", code);
        se_load_code = code;
    } else if ((code & 0xFF000000) == 0xFE000000) {
        if (wave_code_loaded != code && D_800C2B78 != code) {
            wave_code = code;
            wave_state = 1;
            mts_wup_tsk(5);
        }
    } else if ((unsigned int)code >= 0xE0000000 && (unsigned int)code <= 0xE0FFFFFF) {
        if (!str_status) {
            if (str_code == -1) {
                str_fadeout_step = 0;
                str_fade_volume = 0;
            }
            str_reverb = code & 1;
            str_code = code;
            str_status = 1;
            mts_wup_tsk(5);
        } else if (str_code != code) {
            printf("SdSet:Last Stream Not Terminated.(status=%x)\n", str_status);
        } else {
            printf("SdSet:Same Stream is Already Played.(code=%x)\n", code);
        }
    } else {
        switch (code) {
        case 0xFF000005:
            sd_mono = 1;
            break;
        case 0xFF000006:
            sd_mono = 0;
            break;
        case 0xFF000007:
            sd_reverb_mode = 1;
            str_reverb_mode = 0;
            break;
        case 0xFF000008:
            sd_reverb_mode = 0;
            str_reverb_mode = 0;
            break;
        case 0xFF000009:
            sd_reverb_mode = 1;
            str_reverb_mode = 1;
            break;
        case 0xFF0000F4:
            sd_str_fadeout(100);
            printf("*** STR FO(S) ***\n");
            break;
        case 0xFF0000F5:
            sd_str_fadeout(200);
            printf("*** STR FO(M) ***\n");
            break;
        case 0xFF0000F6:
            sd_str_fadeout(500);
            printf("*** STR FO(L) ***\n");
            break;
        case 0xFF0000F7:
            sd_str_fadeout(1000);
            printf("*** STR FO(LL) ***\n");
            break;
        case 0xFF0000F8:
            if (str_code != -1) {
                str_fade_end = 0;
                if (!str_status) {
                    str_fadein_code = code;
                    printf("*** STR FI(M) at Next STR ***\n");
                } else {
                    sd_str_fadein(200);
                    printf("*** STR FI(M) Start ***\n");
                }
            } else {
                printf("*** ERR:STR FI(M) ***\n");
            }
            break;
        case 0xFF0000F9:
            if (str_code != -1) {
                str_fade_end = 0;
                if (!str_status) {
                    str_fadein_code = code;
                    printf("*** STR FI(L) at Next STR***\n");
                } else {
                    sd_str_fadein(500);
                    printf("*** STR FI(L) Start ***\n");
                }
            } else {
                printf("*** ERR:STR FI(L) ***\n");
            }
            break;
        case 0xFF0000FA:
            sd_str_fadeout_stop(100);
            printf("*** STR FO(S)+STOP ***\n");
            break;
        case 0xFF0000FB:
            sd_str_fadeout_stop(200);
            printf("*** STR FO(M)+STOP ***\n");
            break;
        case 0xFF0000FC:
            sd_str_fadeout_stop(500);
            printf("*** STR FO(L)+STOP ***\n");
            break;
        case 0xFF0000FD:
            sd_str_fadeout_stop(1000);
            printf("*** STR FO(LL)+STOP ***\n");
            break;
        case 0xFF0000FE:
            sd_loop_exit = 1;
            break;
        case 0xFFFFFFEC:
            SpuSetIRQ(0);
            break;
        case 0xFFFFFFED:
            SpuSetIRQ(1);
            break;
        case 0xFFFFFFFD:
            sd_str_fadeout_stop(50);
            break;
        }
    }
}
