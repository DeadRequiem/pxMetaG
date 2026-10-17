// Script variables, the linked variables shared with the rest of the game, their copies at the last save, and the save file.
#include "sdk.h"
#include "gcl.h"
#include "gmarea.h"
#include "util.h"

extern int gamed_play_ticks;
extern char D_800C02A8[320];            // radiomem.c's

// Code bytes (big-endian): 0x10 | kind, (0x80 if linked) | bit number, then a 16-bit offset.
#define VAR_KIND(code) (((code) >> 24) & 0xF)
#define VAR_LINKED(code) (((code) & 0xF00000) == 0x800000)
#define VAR_BIT(code) (((code) >> 16) & 0xF)
#define VAR_OFFSET(code) ((code) & 0xFFFF)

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

char var_buffer[2048];
short var_save_link[95];
char var_save_buffer[2048];
char var_area[16];                      // area name at the last save
// [2] options (low 3 bits: the button layout), [6] area's name code, [91] [92] play time (hours, seconds within the hour),
// [93] [94] the play time as saved.
short var_link[95];

void GCL_SaveLinkVar(short *p)
{
    int off;

    off = (char *)p - (char *)var_link;
    *(short *)((char *)var_save_link + off) = *p;
}

unsigned int var_crc32(int len, unsigned char *p)
{
    unsigned int crc;
    int i;

    crc = -1;
    for (; len != 0; len--) {
        crc ^= *p++;
        for (i = 8; i != 0; i--) {
            if (crc & 1) {
                crc = (crc >> 1) ^ 0xEDB88320;
            } else {
                crc >>= 1;
            }
        }
    }
    return ~crc;
}

int GCL_MakeSaveFile(char *buf)
{
    var_save_file *sf;
    var_save_body *body;

    sf = (var_save_file *)buf;
    body = &sf->body;
    body->version = 95;
    body->buffer_size = 2048;
    body->play_ticks = gamed_play_ticks;
    var_link[93] = var_link[91];
    var_link[94] = var_link[92];
    var_save_link[88] = var_link[88];
    var_save_link[93] = var_link[93];
    var_save_link[94] = var_link[94];
    body->reserved[0] = 0;
    body->reserved[1] = 0;
    body->reserved[2] = 0;
    strcpy(body->area, var_area);
    GM_GetAreaHistory((short *)body->history);
    memcpy(body->link, var_save_link, sizeof(var_save_link));
    memcpy(body->buffer, var_save_buffer, sizeof(var_save_buffer));
    memcpy(body->radio, D_800C02A8, sizeof(body->radio));
    sf->size = (char *)(body + 1) - buf;
    sf->crc = var_crc32(sizeof(*body), (unsigned char *)body);
    return sf->size;
}

int GCL_SetLoadFile(var_save_file *sf)
{
    var_save_body *body;

    body = &sf->body;
    if (body->version != 95 || body->buffer_size != 2048) {
        printf("SAVE DATA VERSION ERROR!!\n");
        *(int *)1 = 0;
    }
    if (sf->crc != var_crc32(sizeof(*body), (unsigned char *)body)) {
        printf("CRC ERROR !!\n");
        return 0;
    }
    gamed_play_ticks = body->play_ticks;
    strcpy(var_area, body->area);
    GM_SetAreaHistory((short *)body->history);
    memcpy(var_save_link, body->link, sizeof(var_save_link));
    memcpy(var_save_buffer, body->buffer, sizeof(var_save_buffer));
    memcpy(var_link, body->link, sizeof(var_link));
    memcpy(var_buffer, body->buffer, sizeof(var_buffer));
    memcpy(D_800C02A8, body->radio, sizeof(body->radio));
    return 1;
}

void GCL_InitVar(void)
{
    int keep1, keep2;

    keep2 = var_link[2];
    keep1 = var_link[1];
    memset(var_buffer, 0, sizeof(var_buffer));
    memset(var_link, 0, sizeof(var_link));
    var_link[1] = keep1;
    var_link[2] = keep2;
}

void GCL_InitClearVar(void)
{
    memset(var_buffer, 0, sizeof(var_buffer));
    memset(&var_link[6], 0, sizeof(var_link) - 12);
    GCL_SaveVar();
}

void GCL_SaveVar(void)
{
    memcpy(var_save_link, var_link, sizeof(var_link));
    memcpy(var_save_buffer, var_buffer, sizeof(var_buffer));
    strcpy(var_area, GM_GetArea(0));
}

// Only the first 78 linked variables: the last 17 keep their values.
void GCL_RestoreVar(void)
{
    memcpy(var_link, var_save_link, 156);
    memcpy(var_buffer, var_save_buffer, sizeof(var_buffer));
    GM_SetArea(name_code((unsigned char *)var_area), var_area);
}

// Kinds 0, 5, 7 and 9-15 leave *value as it was.
unsigned char *GCL_GetVar(unsigned char *top, int *type, int *value)
{
    unsigned char *ptr;
    unsigned int code;
    int kind, mask;

    ptr = var_buffer;
    code = top[0] << 24 | top[1] << 16 | top[2] << 8 | top[3];
    kind = VAR_KIND(code);
    *type = kind;
    if (VAR_LINKED(code)) {
        ptr = (unsigned char *)var_link;
    }
    ptr += VAR_OFFSET(code);
    switch (kind) {
    case 1:
    case 6:
    case 8:
        if (kind == 1) {
            *value = *(short *)ptr;
        } else {
            *value = *(unsigned short *)ptr;
        }
        break;
    case 2:
    case 3:
        *value = *ptr;
        break;
    case 4:
        mask = 1 << VAR_BIT(code);
        *value = (*ptr & mask) != 0;
        break;
    }
    return top + 4;
}

unsigned char *GCL_SetVar(unsigned char *top, int value)
{
    unsigned char *ptr;
    unsigned int code;
    int kind, mask;

    ptr = var_buffer;
    code = top[0] << 24 | top[1] << 16 | top[2] << 8 | top[3];
    kind = VAR_KIND(code);
    if (VAR_LINKED(code)) {
        ptr = (unsigned char *)var_link;
    }
    ptr += VAR_OFFSET(code);
    switch (kind) {
    case 1:
    case 6:
    case 8:
        *(short *)ptr = value;
        break;
    case 2:
    case 3:
        *ptr = value;
        break;
    case 4:
        mask = 1 << VAR_BIT(code);
        if (value) {
            *ptr |= mask;
        } else {
            *ptr &= ~mask;
        }
        break;
    }
    return top + 4;
}

unsigned char *GCL_VarSaveBuffer(unsigned char *top)
{
    unsigned char *ptr;
    unsigned int code;
    int type, value, mask;

    GCL_GetVar(top, &type, &value);
    ptr = var_save_buffer;
    code = top[0] << 24 | top[1] << 16 | top[2] << 8 | top[3];
    type = VAR_KIND(code);
    if (VAR_LINKED(code)) {
        ptr = (unsigned char *)var_save_link;
    }
    ptr += VAR_OFFSET(code);
    switch (type) {
    case 1:
    case 6:
    case 8:
        *(short *)ptr = value;
        break;
    case 2:
    case 3:
        *ptr = value;
        break;
    case 4:
        mask = 1 << VAR_BIT(code);
        if (value) {
            *ptr |= mask;
        } else {
            *ptr &= ~mask;
        }
        break;
    }
    return top + 4;
}
