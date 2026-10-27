// The item menu: the item equipped, in a cell at the screen's bottom left, and the list of items opened over
// it; using an item from the list, and the items' effects over time (rations freezing, the PAL key's
// temperature, the time bomb, a cold).
#include "sdk.h"
#include "actor.h"
#include "control.h"
#include "display.h"
#include "gcl.h"
#include "gvd.h"
#include "prim.h"
#include "sound.h"
#include "menuman.h"
#include "menufont.h"
#include "menuitem.h"
#include "menupanel.h"
#include "menulife.h"
#include "rmissile.h"
#include "blast.h"

extern int GM_GameStatus;               // gamed.c's
extern int gamed_flags;
extern int gamed_over_state;
extern int gamed_items_off;
extern SVECTOR gamed_player_pos;
extern int map_shown;
extern unsigned short weapon_kinds[];     // each weapon's kind bits ([-1]: none)
extern unsigned short item_kinds[];     // each item's kind bits


// Each item's description: its name, then its lines. The first is padded with zeros to 196 bytes (as the weapon
// menu's first, whose padding menuweapon_describe writes into).
char *menuitem_descs[24] = {
    "\xB0\x14" "Cigarettes\xD0\x15\x80|Solid Snake's favorite\x80|brand. Smoking is hazardous\x80|to your health."
    "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0" "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0" "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0" "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0" "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0",
    "\xB0\x14Magnifying scope\xD0\x15\x80|Magnifying scope.\x80|Press \x90\x1B to zoom in,\x80|\x90\x18 to zoom out.",
    "\xB0\x14" "Cardboard box A\xD0\x15\x80|< To Heliport > \x80|written on it.",
    "\xB0\x14" "Cardboard box B\xD0\x15\x80|< To Nuclear Warhead\x80|Storage Building >\x80|written on it.",
    "\xB0\x14" "Cardboard box C\xD0\x15\x80|< To Snow Field >\x80|written on it.",
    "\xB0\x14Night-Vision Goggles\xD0\x15\x80|Image intensifier.\x80|Allows sight in\x80|extreme low light.",
    "\xB0\x14Thermal Goggles\xD0\x15\x80|Thermal imaging system\x80|for night-vision use.",
    "\xB0\x14Gas Mask\xD0\x15\x80|Reduces speed of O2 gauge\x80|decrease in poison\x80|gas environment.",
    "\xB0\x14" "Body Armor\xD0\x15\x80|Bulletproof vest.\x80|Reduces damage upon\x80|impact.",
    "\xB0\x14Ketchup\xD0\x15\x80|Italian-tomato-based\x80|food condiment.",
    "\xB0\x14STEALTH\xD0\x15\x80|Renders wearer invisible\x80|through light reflection\x80|system.",
    "\xB0\x14" "BANDANA\xD0\x15\x80|Words <Limitless>\x80|sewn on it.",
    "\xB0\x14" "Camera\xD0\x15\x80|Take photos wherever\x80|you like!",
    "\xB0\x14Rations\xD0\x15\x80|Restores life.\x80|Use by pressing \x90\x1B while\x80|menu is open.",
    "\xB0\x14Medicine\xD0\x15\x80|Cold medicine.\x80|Use by pressing \x90\x1B while\x80|menu is open.",
    "\xB0\x14" "Diazepam\xD0\x15\x80|Anti-anxiety drug.\x80|Temporarily stops\x80|involuntary trembling.",
    "\xB0\x14PAL Card Key\xD0\x15\x80|Emergency input or\x80|override device.",
    "\xB0\x14ID Card\xD0\x15\x80|When equipped,\x80|opens all level 1 security\x80|doors.",
    "\xB0\x14\xC0?\xD0\x15\x80|Identity unknown.\x80|Press \x90\x1B while menu\x80|is open to throw.",
    "\xB0\x14Mine Detector\xD0\x15\x80|When equipped,\x80|buried mines show up\x80|on radar screen.",
    "\xB0\x14MO Disc\xD0\x15\x80|Optic disc containing\x80|Metal Gear exercise data.",
    "\xB0\x14Rope\xD0\x15\x80|Long, durable rope.\x80|Made from nylon fibers.",
    "\xB0\x14Handkerchief\xD0\x15\x80|Sniper Wolf's handkerchief.\x80|Smells faintly of her.",
    "\xB0\x14Suppressor\xD0\x15\x80|For SOCOM pistol.\x80|Muffles report, blast\x80|and flash of it.",
};

// The descriptions that replace others: the rations' and the ketchup's while frozen, the mine detector's on
// the hard difficulties.
struct {
    char *frozen[2];
    char mine_hard[60];
} menuitem_alt_descs = {
    {
        "\xB0\x14Rations\xD0\x15\x80|Frozen.\x80|Melt it before\x80|you eat.",
        "\xB0\x14Ketchup\xD0\x15\x80|Frozen.\x80|Melt it before\x80|you use.",
    },
    "\xB0\x14Mine Detector\xD0\x15\x80|Cannot be used in\x80|HARD or EXTREME mode.",
};

typedef struct {
    char *name;
    int image;                          // the picture's resource number (12 to 32)
} menuitem_info;

// Each item's short name and picture.
menuitem_info menuitem_names[24] = {
    {"CIGS", 14},    {"SCOPE", 30},   {"C.BOX A", 17},  {"C.BOX B", 17},  {"C.BOX C", 17},  {"N.V.G", 15},
    {"THERM.G", 16}, {"GASMASK", 19}, {"B.ARMOR", 18},  {"KETCHUP", 25},  {"STEALTH", 32},  {"BANDANA", 31},
    {"CAMERA", 12},  {"RATION", 22},  {"MEDICINE", 21}, {"DIAZEPAM", 21}, {"PAL KEY", 23},  {"CARD", 27},
    {"TIMER.B", 26}, {"MINE.D", 20},  {"DISC", 28},     {"ROPE", 24},     {"HANDKER", 29},  {"SUPPR.", 13},
};

int menuitem_kept;                      // the item to come back to: put away by the quick button, or blocked
menu_image menuitem_images[21];         // resources 12 to 32

// The items' pictures; the rations' and the card's with palettes 46 and 47.
void menuitem_get_images(void)
{
    int i;
    int n;
    int pal;

    for (i = 0; i < 21; i++) {
        n = i + 12;
        if (n == 22) {
            pal = 46;
        } else {
            pal = n == 27 ? 47 : 0;
        }
        menu_image_from_res(&menuitem_images[i], n, pal);
    }
}

menu_image *menuitem_image(int item)
{
    return &menuitem_images[menuitem_names[item].image - 12];
}

// Shows an item's description; the card's with its level written in (its 46th character).
void menuitem_describe(int item)
{
    char *s;

    s = menuitem_descs[item];
    if (var_link[69] == 1) {
        switch (item) {
        case 13:
            s = menuitem_alt_descs.frozen[0];
            break;
        case 9:
            s = menuitem_alt_descs.frozen[1];
            break;
        }
    }
    if (item == 17) {
        s[45] = var_link[54] + '0';
    }
    if (item == 19 && var_link[1] >= 2) {
        s = menuitem_alt_descs.mine_hard;
    }
    menu_desc_print(s);
}

// Whether an item cannot be equipped now.
int menuitem_blocked(int item)
{
    int bit;

    if ((weapon_kinds[var_link[14]] & 0x200) && (item_kinds[item] & 1)) {
        return 1;
    }
    if ((gamed_flags & 0x42) && item >= 2 && item <= 4) {
        return 1;
    }
    if (rmissile.guided != 0) {
        if (item >= 2 && item <= 4) {
            return 1;
        }
        if (item == 1 || item == 12) {
            return 1;
        }
    }
    bit = 1 << item;
    return (gamed_items_off & bit) != 0;
}

// The PAL key's shape (n: 0 normal, 1 hot, 2 cold): its palette and picture to VRAM, then a sprite of it.
void menuitem_draw_pal_key(menu_work *work, unsigned long *ot, int n)
{
    unsigned char *pal;
    unsigned char *img;
    RECT r;
    RECT r2;
    menu_prims *prims;
    SPRT *s;

    pal = menu_res_palette(n * 2 + 33);
    img = menu_res_image(n * 2 + 34);
    r.x = 960;
    r.y = 336;
    r.w = 16;
    r.h = 1;
    LoadImage(&r, (unsigned long *)(pal + 4));
    r2.x = 960;
    r2.y = 337;
    r2.w = img[2];
    r2.h = img[3];
    LoadImage(&r2, (unsigned long *)(img + 4));
    prims = work->prims;
    s = (SPRT *)prims->next;
    prims->next += sizeof(SPRT);
    s->v0 = 81;
    s->x0 = 230;
    s->u0 = 0;
    s->y0 = 116;
    s->w = img[2] * 4;
    s->h = img[3];
    *(unsigned long *)&s->r0 = 0x80808080;
    s->clut = getClut(r.x, r.y);
    setlen(s, 4);
    setcode(s, 0x64);
    addPrim(ot, s);
}

// The item cell (the panel's draw routine): the picture and count, or "NO ITEM", and its frame.
void menuitem_draw_cell(menu_work *work, unsigned long *ot, int x, int y, menu_entry *e)
{
    menu_image *image;
    menu_prims *prims;
    SPRT *s;
    unsigned long color;
    menu_text t;

    if (e->id >= 0) {
        image = menuitem_image(e->id);
        menu_image_load(image);
        if (menuitem_blocked(e->id)) {
            menu_draw_blocked(work->prims, x, y);
        }
        if (var_link[69] == 1 && (e->id == 13 || e->id == 9)) {
            menu_draw_frozen(work->prims, x, y);
        }
        if (item_kinds[e->id] & 0x2000) {
            menu_number_of(work, x, y + 11, e->count, var_link[48 + e->id]);
        } else if (e->id == 17) {
            t.x = x;
            t.y = y + 14;
            t.flags = 0;
            t.color = 0x64808080;
            menu_draw_text(work->prims, &t, "LV.");
            t.y -= 2;
            menu_draw_number(work->prims, &t, var_link[54]);
        } else if (e->id == 18) {
            menu_number_at(work, ot, x + 10, y + 10, var_link[55], 0);
        }
        if (image->uv_clut != 0) {
            prims = work->prims;
            s = (SPRT *)prims->next;
            prims->next += sizeof(SPRT);
            color = e->pos == 0 ? 0x808080 : 0x404040;
            menu_image_sprite(s, image, x, y);
            setlen(s, 4);
            *(unsigned long *)&s->r0 = color;
            setcode(s, 0x64);
            addPrim(ot, s);
        }
        menu_print(work, ot, x + 46, y + 22, menuitem_names[e->id].name, 1);
    } else {
        menu_print(work, ot, x + 46, y + 22, "NO ITEM", 1);
    }
    menu_cell_frame(work->prims, x, y, e->pos == 0 ? e->cell == 0 : 0);
}

// The menu shut: the item under the cursor equipped if it can be, else none.
void menuitem_close(menu_work *work)
{
    menu_list *list;
    int id;
    short *equipped;

    list = work->items.list;
    work->items.state = 0;
    menu_entry_copy(&work->items.cur, &list->entries[list->cur]);
    if (work->items.cur.count <= 0) {
        work->items.cur.id = -1;
    }
    id = work->items.cur.id;
    equipped = &var_link[15];
    if (id >= 0 && !menuitem_blocked(id)) {
        *equipped = id;
        menu_image_load_fixed(menuitem_image(id), 0);
        work->items.last = *equipped;
    } else {
        if (id != -1) {
            menuitem_kept = id;
        }
        var_link[15] = -1;
        work->items.cur.id = -1;
    }
    work->items.timer = 10;
    menu_list_free(work->items.list);
    menu_desc_close();
    sound_play_with(0, 63, 20);
}

int menuitem_frames = 0;                // frames the cursor has rested on an item
int menuitem_described = 0;             // its description is shown

// Opens the menu: the list is an empty entry (NO ITEM) at the kept item's place, the card after the item
// equipped (or after the empty entry), and the items carried. Returns 1 if it opened.
int menuitem_open(menu_work *work)
{
    menu_list *list;
    int i;
    int n;
    int k;
    int card;

    if (!(GM_GameStatus & 0x40000)) {
        n = 0;
        for (i = 0; i < 24; i++) {
            if (var_link[37 + i] > 0) {
                n++;
            }
        }
        list = menu_list_new(n + 1);
        work->items.list = list;
        if (list == 0) {
            return 0;
        }
        if (var_link[15] != -1 && var_link[15] != 17) {
            menuitem_kept = var_link[15];
        } else if (menuitem_kept < 0) {
            menuitem_kept = 0;
        }
        k = 0;
        card = var_link[54] > 0 ? 0 : -1;
        for (i = 0; i < 24; i++) {
            if (i == menuitem_kept) {
                menu_entry_set(&list->entries[k], -1, 1);
                k++;
                if (card == 0) {
                    if (var_link[15] == -1) {
                        menu_entry_set(&list->entries[k], 17, var_link[54]);
                        k++;
                    } else {
                        card = 1;
                    }
                }
            }
            if (var_link[37 + i] > 0 && i != 17) {
                menu_entry_set(&list->entries[k], i, var_link[37 + i]);
                k++;
            }
            if (card > 0) {
                menu_entry_set(&list->entries[k], 17, var_link[54]);
                k++;
                card = 0;
            }
        }
    } else {
        list = menu_list_new(1);
        work->items.list = list;
        if (list == 0) {
            return 0;
        }
        menu_entry_set(&list->entries[0], -1, 1);
    }
    if (!menu_desc_open(0)) {
        menu_list_free(list);
        return 0;
    }
    menuitem_described = 0;
    menuitem_frames = 0;
    work->items.state = 2;
    menu_unfold_reset();
    menu_images_reset(menuitem_images, 21);
    menu_list_start(work->items.list, work->items.cur.id);
    sound_play_with(0, 63, 21);
    return 1;
}

// The item cell or menu each frame, by the panel's state.
void menuitem_update(menu_work *work, unsigned long *ot)
{
    menu_entry *e;
    int n;
    int changed;
    unsigned short t;

    switch (work->items.state) {
    case 0:
        t = work->items.timer;
        if (t) {
            work->items.timer = t - 1;
            n = t % 4;
            if (n >= 2) {
                menu_panel_draw(work, ot, &work->items);
                if (n == 3 && work->items.cur.id != var_link[15] && menuitem_blocked(work->items.cur.id) &&
                    display_hold == 0) {
                    sound_play_with(0, 63, 54);
                }
            }
            break;
        }
        changed = 0;
        if (menuitem_blocked(var_link[15])) {
            menuitem_kept = var_link[15];
            var_link[15] = -1;
            work->items.timer = 19;
            break;
        }
        if (work->items.cur.id != var_link[15]) {
            changed = 1;
            if (work->items.cur.id != -1 && work->items.cur.id != 17) {
                menuitem_kept = work->items.cur.id;
            }
            work->items.cur.id = var_link[15];
        }
        if (var_link[15] >= 0) {
            if (changed) {
                menu_image_load_fixed(menuitem_image(var_link[15]), 0);
                work->items.last = var_link[15];
            }
            work->items.cur.count = var_link[37 + var_link[15]];
            menu_panel_draw(work, ot, &work->items);
        }
        break;
    case 2:
        if (menu_unfold_open()) {
            work->items.state = 1;
        }
        menuitem_frames = 0;
        // and on, drawn as open
    case 1:
        e = &work->items.list->entries[work->items.list->cur];
        if (GM_GameStatus & 0x1000) {
            menuitem_described = 0;
            menuitem_frames = 0;
        }
        if (e->pos == 0 && e->id >= 0) {
            if (menuitem_described == 0 && ++menuitem_frames == 4) {
                menuitem_describe(e->id);
                menuitem_described = 1;
            }
        } else {
            menuitem_described = 0;
            menuitem_frames = 0;
        }
        if (menuitem_described) {
            if (e->id == 16) {
                menuitem_draw_pal_key(work, ot, var_link[65]);
            }
            menu_desc_draw(work, ot, "EQUIP");
        }
        menu_panel_draw_list(work, ot, &work->items);
        break;
    case 3:
        if (menu_unfold_close()) {
            work->open = 0;
            actor_pause_mask &= ~4;
            menuitem_close(work);
        } else {
            menu_panel_draw_list(work, ot, &work->items);
        }
        break;
    }
}

// Uses the item under the cursor when its button (0x20) is pressed: the rations and ketchup restore life,
// the medicine cures a cold, the diazepam stops trembling, the time bomb is thrown away.
void menuitem_use(menu_list *list, int press)
{
    menu_entry *e;
    int add;

    if (!(press & 0x20)) {
        return;
    }
    e = &list->entries[list->cur];
    if (e->count <= 0) {
        return;
    }
    switch (e->id) {
    case 9:
    case 13:
        if (var_link[69] != 0) {
            sound_play_with(0, 63, 115);
            return;
        }
        if (var_link[11] == var_link[12]) {
            sound_play_with(0, 63, 35);
            return;
        }
        if (e->id == 13) {
            add = var_link[1] == 0 ? 384 : 256;
        } else {
            add = 64;
            e->id = -1;                 // the step at the end then takes one from var_link[36] (open-items.md)
            var_link[46] = 0;
        }
        var_link[11] += add;
        var_link[86]++;
        if (var_link[11] > var_link[12]) {
            var_link[11] = var_link[12];
        }
        sound_play_with(0, 63, 12);
        break;
    case 14:
        if (var_link[13] & 1) {
            var_link[13] &= ~1;
            var_link[75] = 0;
            var_link[77] = 0;
        }
        sound_play_with(0, 63, 34);
        break;
    case 15:
        var_link[13] |= 4;
        if (var_link[73] < 0) {
            var_link[73] = 0;
        }
        var_link[73] += 1200;
        sound_play_with(0, 63, 34);
        break;
    case 18:
        if ((gamed_flags & 0x362) || rmissile.guided != 0 || menuitem_blocked(18)) {
            sound_play_with(0, 63, 35);
            return;
        }
        e->id = -1;
        var_link[55] = -1;
        gamed_flags |= 0x80000;
        sound_play_with(0, 63, 33);
        return;
    default:
        return;
    }
    e->count = var_link[37 + e->id] - 1;
    var_link[37 + e->id] = e->count;
}

// The items' effects, one each 30 frames: the rations' temperature, the PAL key's, the time bomb's count, a
// cold coming on, and var_link[90] counted.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void menuitem_timers(void)
{
    int rate;
    int step;
    int t;
    int blast[5];
    MATRIX m;

    if (actor_pause_mask != 0) {
        return;
    }
    switch (gv_frame_count % 30) {
    case 0:
        if (var_link[50] > 0) {
            rate = var_link[64];
            if (rate == 0) {
                rate = 10;
            }
            if (var_link[15] == 13) {
                if (rate > 0) {
                    rate += var_link[70];
                } else {
                    rate = var_link[70];
                }
            }
            var_link[71] += rate;
            if (var_link[71] < var_link[72]) {
                if (var_link[69] == 0) {
                    var_link[69] = 1;
                }
                var_link[71] = var_link[72];
            }
            if (var_link[71] >= 0) {
                if (var_link[69] == 1) {
                    var_link[69] = 0;
                    if (var_link[15] == 13 || var_link[15] == 9) {
                        sound_play_with(0, 63, 119);
                    }
                }
                var_link[71] = 0;
            }
        }
        break;
    case 1:
        if (var_link[53] > 0) {
            if (var_link[64] == 0) {
                if (var_link[65] == 0) {
                    var_link[66] = 0;
                    break;
                }
                step = var_link[66] < 0 ? 10 : -10;
            } else {
                step = var_link[64];
            }
            var_link[66] += step;
            t = var_link[66];
            if (t > var_link[67]) {
                var_link[65] = 1;
                var_link[66] = var_link[67];
            } else if (t < var_link[68]) {
                var_link[65] = 2;
                var_link[66] = var_link[68];
            } else if (t >= 0 && var_link[65] == 2) {
                var_link[65] = 0;
            } else if (t <= 0 && var_link[65] == 1) {
                var_link[65] = 0;
            }
        }
        break;
    case 2:
        if (var_link[55] > 0 && !(GM_GameStatus & 0xDC000000) && gamed_over_state == 0 && !menuitem_blocked(18)) {
            if (--var_link[55] <= 0) {
                if (gamed_flags & 0x800000) {
                    var_link[55] = 1;
                    break;
                }
                blast[0] = 1024;
                blast[1] = 5;
                blast[2] = 1024;
                blast[3] = 2000;
                blast[4] = 10;
                m = prim_identity;
                GM_CurrentMap = map_shown;
                m.t[0] = gamed_player_pos.vx;
                m.t[1] = gamed_player_pos.vy;
                m.t[2] = gamed_player_pos.vz;
                blast_new(&m, blast);
                var_link[15] = -1;
                var_link[13] |= 8;
            } else if (var_link[15] == 18) {
                sound_play_with(0, 63, 117);
            }
        }
        break;
    case 3:
        if (var_link[77] < 0) {
            if (--var_link[75] < var_link[76]) {
                var_link[75] = var_link[76];
                var_link[13] |= 1;
            }
        } else {
            var_link[75] = 0;
        }
        break;
    case 4:
        var_link[90]++;
        break;
    }
}

// The item menu's routine (routine 2): opens the menu by its button, or switches the item equipped on and off
// by the quick button (4); while the menu is open, moves the cursor and uses items.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void menuitem_act(menu_work *work, unsigned long *ot)
{
    pad_state *pad;
    int prev;
    int n;

    pad = work->pad;
    if (work->open == 0) {
        if (GM_GameStatus & 0x80400) {
            return;
        }
        if (!(gamed_flags & 0x20208000)) {
            if (menu_panel_held(&work->items, pad)) {
                if (menuitem_open(work)) {
                    work->open = 2;
                    actor_pause_mask |= 4;
                }
            } else if (!(GM_GameStatus & 0x40000) && (pad->press & 4)) {
                prev = var_link[15];
                if (prev >= 0) {
                    var_link[15] = -1;
                } else if (!menuitem_blocked(work->items.last) && var_link[37 + work->items.last] > 0) {
                    var_link[15] = work->items.last;
                }
                if (prev != var_link[15]) {
                    sound_play_with(0, 63, 20);
                }
            }
        }
    } else if (work->open == 2) {
        if (menu_panel_released(&work->items, pad)) {
            work->items.state = 3;
        } else if (menu_unfold_get() >= 256) {
            menu_panel_cursor(&work->items, pad);
            menuitem_use(work->items.list, pad->press);
        }
    } else {
        if (work->open == 4) {
            return;
        }
        if (var_link[15] >= 0) {
            n = menu_unfold_get();
            if (n >= 255) {
                return;
            }
            menu_panel_draw_at(work, ot, &work->items, -n / 4, 0);
        }
        work->items.timer = 0;
        return;
    }
    menuitem_update(work, ot);
    menuitem_timers();
}

// The item equipped (or the last) loaded for the cell.
void menuitem_load_current(menu_work *work)
{
    int id;

    menufont_marks_load();
    id = work->items.cur.id;
    if (id == -1) {
        id = work->items.last;
    }
    if (id != -1) {
        menu_image_load_fixed(menuitem_image(id), 0);
    }
}

// The menus' item set-up (fourth of menuman_inits).
void menuitem_init(menu_work *work)
{
    work->routines[2] = menuitem_act;
    work->items.cur.id = -1;
    work->items.cur.cell = 1;
    work->items.state = 0;
    work->items.cur.pos = 0;
    work->items.last = -1;
    work->active |= 4;
    menuitem_kept = 0;
    menu_panel_style(&work->items, 0, menuitem_draw_cell);
    menuitem_get_images();
    menuitem_load_current(work);
    menufont_marks_get();
}

void menuitem_die(menu_work *work)
{
    work->active &= ~4;
}

void menuitem_forget(void)
{
    menuitem_kept = 0;
}
