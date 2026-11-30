// Script system: script.c runs blocks and procedures, parse.c reads values, expr.c works out expressions,
// var.c keeps the variables and the save file, basic.c the basic commands, gcl.c starts it. Script data is big-endian.
#ifndef GCL_H
#define GCL_H

typedef struct {
    unsigned short argc;
    int *argv;
} script_args;

typedef struct {
    unsigned short code;
    int (*func)(unsigned char *args);   // returns 1 to end the block (return)
} script_command;

typedef struct script_table {
    struct script_table *next;
    int count;
    script_command *commands;
} script_table;

typedef struct {
    unsigned short *procs;              // code and offset (from data) per procedure, to a 0 word
    unsigned char *data;                // procedure offsets count from here
    unsigned char *main;
} script_file;

// gcl.c and script.c
extern int gcl_scenario;
extern script_table *script_commands;
extern script_args script_no_args;
extern script_file script_loaded;

int gcl_load_file(void *data, int id);
void GCL_ChangeSenerioCode(int scenario);
void GCL_StartDaemon(void);
void GCL_ResetSystem(void);

int GCL_AddCommMulti(script_table *t);
script_command *script_find_command(int code);
int GCL_Command(unsigned char *p);
unsigned char *script_fix_procs(unsigned char *p);
unsigned char *script_find_proc(int code);
int GCL_ForceExecProc(int code, script_args *args);
int GCL_ExecProc(int code, script_args *args);
int GCL_Proc(unsigned char *p);
int GCL_LoadScript(unsigned char *data);
int GCL_ExecBlock(unsigned char *p, script_args *args);
void GCL_ExecScript(void);

// parse.c
extern int *parse_arg_sp;
extern unsigned char **parse_options_sp;
extern unsigned char *parse_arg_top;
extern int parse_args[32];
extern unsigned char *parse_options[8];
void GCL_SetArgTop(unsigned char *p);
unsigned char *GCL_GetNextValue(unsigned char *top, int *type, int *value);
void parse_reset_args(void);
int *parse_push_args(script_args *args);
void parse_pop_args(int *saved);
int parse_arg(int n);
void parse_reset_options(void);
void parse_push_options(unsigned char *p);
void parse_pop_options(void);
unsigned char *GCL_GetOption(char c);
int parse_int(unsigned char *p);
int parse_vector(unsigned char *p, short *out);
char *parse_string(unsigned char *p);
unsigned char *parse_next(void);
int parse_next_int(void);
int parse_next_vector(short *out);
void parse_skip(unsigned char *p);
void GCL_ParseInit(void);

// basic.c
void GCL_InitBasicCommands(void);

// expr.c
int expr_op(int op, int a, int b);
int GCL_Expr(unsigned char *expr, int *out);

// var.c
// Save file body: 0xA36 bytes of fields, padded to 0xA38. The CRC covers the 2 padding bytes, which nothing writes.
typedef struct {
    int version;
    int buffer_size;
    int play_ticks;
    int reserved[3];
    char area[16];
    char history[16];                   // GM_GetAreaHistory's
    short link[95];
    char buffer[2048];
    char radio[320];
} var_save_body;

typedef struct {
    int size;
    unsigned int crc;
    var_save_body body;
} var_save_file;

extern char var_buffer[2048];
extern short var_save_link[95];
extern char var_save_buffer[2048];
extern char var_area[16];
extern short var_link[95];
// var_link from 14 read as fields, at a label of its own: the original reads them so (with var_link[n] the
// compiler keeps the address in a register and the order changes).
typedef struct {
    short weapon;
    short item;
    short f20;
    short ammo[1];                      // by weapon
} link_view;
extern link_view D_800B7534;
void GCL_SaveLinkVar(short *p);
unsigned int var_crc32(int len, unsigned char *p);
void GCL_InitVar(void);
void GCL_InitClearVar(void);
void GCL_SaveVar(void);
void GCL_RestoreVar(void);
int GCL_MakeSaveFile(char *buf);
int GCL_SetLoadFile(var_save_file *sf);
unsigned char *GCL_GetVar(unsigned char *top, int *type, int *value);
unsigned char *GCL_SetVar(unsigned char *top, int value);
unsigned char *GCL_VarSaveBuffer(unsigned char *top);

#endif
