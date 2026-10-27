// The weapon menu: the weapon equipped, in a cell at the screen's bottom right, and the list of weapons opened
// over it.
#include "sdk.h"
#include "actor.h"
#include "display.h"
#include "gcl.h"
#include "sound.h"
#include "menuman.h"
#include "menufont.h"
#include "menupanel.h"
#include "menulife.h"
#include "menuweapon.h"
#include "rmissile.h"

extern int GM_GameStatus;               // gamed.c's
extern int gamed_flags;
extern short gamed_weapon_changed;
extern int gamed_weapons_off;
extern short gamed_mag_rounds;
extern short gamed_mag_size;
extern unsigned short weapon_kinds[];     // each weapon's kind bits ([-1]: none)
extern unsigned short item_kinds[];     // each item's kind bits


typedef struct {
    char *name;
    int image;                          // the picture's resource number (1 to 11)
} menuweapon_info;

// Each weapon's short name and picture.
menuweapon_info menuweapon_names[10] = {
    {"SOCOM", 1}, {"FA-MAS", 3}, {"GRENADE", 5}, {"NIKITA", 10}, {"STINGER", 9},
    {"CLAYMORE", 8}, {"C4", 7}, {"STUN.G", 6}, {"CHAFF.G", 11}, {"PSG1", 4},
};

// Each weapon's description: its name, then its lines. The SOCOM's is padded with zeros to 200 bytes;
// menuweapon_describe writes its bytes 112 to 114, past the end of the text.
char *menuweapon_descs[10] = {
    "\xB0\x14Socom Pistol\xD0\x15\x80|Semi-automatic pistol.\x80|Hold down \x80#\x90\x1D to aim.\x80|Release to fire."
    "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0" "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0" "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0" "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0" "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0"
    "\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0\0" "\0\0\0\0\0",
    "\xB0\x14" "FAMAS\xD0\x15\x80|Assault rifle.\x80|Press \x80#\x90\x1D to fire. Hold\x80|"
    "down \x80#\x90\x1D for full-auto.",
    "\xB0\x14Grenade\xD0\x15\x80|Frag grenade.\x80|Press \x80#\x90\x1D to pull pin.\x80|Release to throw.",
    "\xB0\x14Remote-Controlled missile.\xD0\x15\x80|Press \x80#\x90\x1D to fire.\x80|"
    "Use directional buttons\x80|to control after firing.",
    "\xB0\x14Stinger Missile\xD0\x15\x80|Portable SAM.\x80|Aim with directional\x80|"
    "buttons and press \x80#\x90\x1D to fire.",
    "\xB0\x14" "Claymore\xD0\x15\x80|Press \x80#\x90\x1D to set.\x80|Explode when object is\x80|within range.",
    "\xB0\x14" "C4\xD0\x15\x80|Plastic explosive.\x80|Press \x80#\x90\x1D to set.\x80|Press \x80#\x90$ to detonate.",
    "\xB0\x14Stun Grenade\xD0\x15\x80|Disables all enemies.\x80|Press \x80#\x90\x1D to pull pin.\x80|Release to throw.",
    "\xB0\x14" "Chaff grenade\xD0\x15\x80|Disables electronics.\x80|Press \x80#\x90\x1D to pull pin.\x80|"
    "Release to throw.",
    "\xB0\x14PSG1\xD0\x15\x80|Sniper rifle.\x80|Aim with directional\x80|buttons, press \x80#\x90\x1D to fire.",
};

int menuweapon_kept;                    // the weapon to come back to: put away by the quick button, or blocked
menu_image menuweapon_images[11];       // resources 1 to 11

// The weapons' pictures.
void menuweapon_get_images(void)
{
    int i;
    int n;

    for (i = 0; i < 11; i++) {
        n = i + 1;
        menu_image_from_res(&menuweapon_images[i], n, 0);
    }
}

void menuweapon_reset_images(void)
{
    menu_images_reset(menuweapon_images, 11);
}

// A weapon's picture: the SOCOM's with the suppressor fitted (var_link[60] 0) is picture 2.
menu_image *menuweapon_image(int weapon)
{
    int n;

    if (weapon == 0 && var_link[60] == 0) {
        n = 2;
    } else {
        n = menuweapon_names[weapon].image;
    }
    n--;
    return &menuweapon_images[n];
}

// Whether a weapon cannot be equipped now.
int menuweapon_blocked(int weapon)
{
    int bit;

    if ((item_kinds[var_link[15]] & 1) && (weapon_kinds[weapon] & 0x200)) {
        return 1;
    }
    if ((gamed_flags & 0x10000) && weapon == 9) {
        return 1;
    }
    if ((gamed_flags & 0x40) && weapon == 4) {
        return 1;
    }
    if ((GM_GameStatus & 0x800001) && weapon == 3) {
        return 1;
    }
    if (rmissile.guided != 0) {
        if (weapon == 4 || weapon == 9) {
            return 1;
        }
    }
    bit = 1 << weapon;
    return (gamed_weapons_off & bit) != 0;
}

// Shows a weapon's description. For the SOCOM, bytes 112 to 114 of its are set by the suppressor (not shown:
// the text ends before them).
void menuweapon_describe(int weapon)
{
    if (weapon == 0) {
        if (var_link[60] == 0) {
            menuweapon_descs[weapon][112] = 0xD0;
            menuweapon_descs[weapon][113] = 3;
            menuweapon_descs[weapon][114] = 0;
        } else {
            menuweapon_descs[weapon][112] = 0x90;
            menuweapon_descs[weapon][113] = 0xB6;
            menuweapon_descs[weapon][114] = 0x91;
        }
    }
    menu_desc_print(menuweapon_descs[weapon]);
}

// The weapon cell (the panel's draw routine): the picture and ammunition, or "NO ITEM"; on the menu's own cell
// the magazine's rounds in place of the name while it has a size; and its frame.
void menuweapon_draw_cell(menu_work *work, unsigned long *ot, int x, int y, menu_entry *e)
{
    menuweapon_info *info;
    menu_image *image;
    menu_prims *prims;
    SPRT *s;
    unsigned long color;
    int id;
    int red;

    x += 4;
    id = e->id;
    if (id >= 0) {
        if (menuweapon_blocked(id)) {
            menu_draw_blocked(work->prims, x, y);
        }
        if ((unsigned short)e->count < 10000) {
            menu_number_of(work, x, y + 11, e->count, var_link[27 + e->id]);
        }
        info = &menuweapon_names[id];
        image = menuweapon_image(id);
        if (e->cell == 0) {
            menu_image_load(image);
        } else if (image->slot < 16) {
            menu_image_load_fixed(image, 1);
        }
        if (image->uv_clut != 0) {
            prims = work->prims;
            s = (SPRT *)prims->next;
            prims->next += sizeof(SPRT);
            color = e->pos == 0 ? 0x808080 : 0x404040;
            *(unsigned long *)&s->r0 = color;
            menu_image_sprite(s, image, x, y);
            setlen(s, 4);
            setcode(s, 0x64);
            addPrim(ot, s);
        }
        if (e->cell == 0) {
            menu_print(work, ot, x + 46, y + 22, info->name, 1);
        } else if (gamed_mag_size > 0) {
            red = var_link[14] == 1 ? 3 : 0;
            menu_draw_rounds(work, ot, x + 45, y + 20, gamed_mag_rounds, gamed_mag_size, red);
        } else {
            menu_print(work, ot, x + 46, y + 22, info->name, 1);
        }
    } else {
        menu_print(work, ot, x + 46, y + 22, "NO ITEM", 1);
    }
    menu_cell_frame(work->prims, x, y, e->pos == 0 ? e->cell == 0 : 0);
}

// The menu shut: the weapon under the cursor equipped if it can be, else none.
void menuweapon_close(menu_work *work)
{
    menu_list *list;
    int id;
    short *equipped;

    list = work->weapons.list;
    work->weapons.state = 0;
    menu_entry_copy(&work->weapons.cur, &list->entries[list->cur]);
    id = work->weapons.cur.id;
    equipped = &var_link[14];
    if (id >= 0 && !menuweapon_blocked(id)) {
        gamed_weapon_changed = 1;
        *equipped = work->weapons.cur.id;
        if (*equipped >= 0) {
            menu_image_load_fixed(menuweapon_image(work->weapons.cur.id), 1);
        }
        work->weapons.last = *equipped;
    } else {
        if (id != -1) {
            menuweapon_kept = id;
            work->weapons.last = id;
        }
        var_link[14] = -1;
        work->weapons.cur.id = -1;
        gamed_weapon_changed = 1;
    }
    work->weapons.timer = 10;
    menu_list_free(work->weapons.list);
    menu_desc_close();
    sound_play_with(0, 63, 20);
}

int menuweapon_frames = 0;              // frames the cursor has rested on a weapon
int menuweapon_described = 0;           // its description is shown

// Opens the menu: the list is an empty entry (NO ITEM) at the kept weapon's place and the weapons carried.
// Returns 1 if it opened.
int menuweapon_open(menu_work *work)
{
    menu_list *list;
    int i;
    int n;
    int k;

    if (!(GM_GameStatus & 0x40000)) {
        n = 0;
        for (i = 0; i < 10; i++) {
            if (var_link[17 + i] >= 0) {
                n++;
            }
        }
        list = menu_list_new(n + 1);
        work->weapons.list = list;
        if (list == 0) {
            return 0;
        }
        if (var_link[14] != -1) {
            menuweapon_kept = var_link[14];
        } else if (menuweapon_kept < 0) {
            menuweapon_kept = 0;
        }
        k = 0;
        for (i = 0; i < 10; i++) {
            if (i == menuweapon_kept) {
                menu_entry_set(&list->entries[k], -1, 1);
                k++;
            }
            if (var_link[17 + i] >= 0) {
                menu_entry_set(&list->entries[k], i, var_link[17 + i]);
                k++;
            }
        }
    } else {
        list = menu_list_new(1);
        work->weapons.list = list;
        if (list == 0) {
            return 0;
        }
        menu_entry_set(&list->entries[0], -1, 1);
    }
    if (!menu_desc_open(1)) {
        menu_list_free(list);
        return 0;
    }
    menuweapon_described = 0;
    menuweapon_frames = 0;
    work->weapons.state = 2;
    menu_unfold_reset();
    menu_images_reset(menuweapon_images, 11);
    menu_list_start(work->weapons.list, work->weapons.cur.id);
    sound_play_with(0, 63, 21);
    return 1;
}

// The weapon cell or menu each frame, by the panel's state.
void menuweapon_update(menu_work *work, unsigned long *ot)
{
    menu_entry *e;
    int n;
    int changed;
    unsigned short t;

    switch (work->weapons.state) {
    case 0:
        t = work->weapons.timer;
        if (t) {
            work->weapons.timer = t - 1;
            n = t % 4;
            if (n >= 2) {
                menu_panel_draw(work, ot, &work->weapons);
                if (n == 3 && var_link[14] != work->weapons.cur.id && menuweapon_blocked(work->weapons.cur.id) &&
                    display_hold == 0) {
                    sound_play_with(0, 63, 54);
                }
            }
            break;
        }
        changed = 0;
        if (menuweapon_blocked(var_link[14])) {
            gamed_weapon_changed = 1;
            menuweapon_kept = var_link[14];
            var_link[14] = -1;
            work->weapons.timer = 19;
            break;
        }
        if (var_link[14] != work->weapons.cur.id) {
            gamed_weapon_changed = 1;
            printf("HERE %d\n", work->weapons.cur.id);
            changed = 1;
            if (work->weapons.cur.id != -1) {
                menuweapon_kept = work->weapons.cur.id;
            }
            work->weapons.cur.id = var_link[14];
        }
        if (var_link[14] >= 0) {
            if (changed) {
                menu_image_load_fixed(menuweapon_image(var_link[14]), 1);
                work->weapons.last = var_link[14];
            }
            work->weapons.cur.count = var_link[17 + var_link[14]];
            menu_panel_draw(work, ot, &work->weapons);
        }
        break;
    case 2:
        if (menu_unfold_open()) {
            work->weapons.state = 1;
        }
        // and on, drawn as open
    case 1:
        e = &work->weapons.list->entries[work->weapons.list->cur];
        if (e->pos == 0 && e->id >= 0) {
            if (menuweapon_described == 0 && ++menuweapon_frames == 4) {
                menuweapon_describe(e->id);
                menuweapon_described = 1;
            }
        } else {
            menuweapon_described = 0;
            menuweapon_frames = 0;
        }
        if (menuweapon_described) {
            menu_desc_draw(work, ot, "WEAPON");
        }
        menu_panel_draw_list(work, ot, &work->weapons);
        break;
    case 3:
        if (menu_unfold_close()) {
            work->open = 0;
            actor_pause_mask &= ~4;
            menuweapon_close(work);
        } else {
            menu_panel_draw_list(work, ot, &work->weapons);
        }
        break;
    }
}

// The weapon menu's routine (routine 1): opens the menu while its button is held, or switches the weapon
// equipped off and on by the quick button (8); while the menu is open, moves the cursor.
// Not built from this C: the build uses the original assembly (decompiled.csv kind asm) until it matches.
void menuweapon_act(menu_work *work, unsigned long *ot)
{
    pad_state *pad;
    int prev;
    int n;

    pad = work->pad;
    if (work->open == 0) {
        if (GM_GameStatus & 0x80400) {
            return;
        }
        if (!(gamed_flags & 0x20408000)) {
            if (menu_panel_held(&work->weapons, pad)) {
                if (menuweapon_open(work)) {
                    work->open = 1;
                    actor_pause_mask |= 4;
                    menu_unfold_reset();
                }
            } else if (!(GM_GameStatus & 0x40000) && (pad->press & 8)) {
                prev = var_link[14];
                if (prev >= 0) {
                    var_link[14] = -1;
                } else if (!menuweapon_blocked(work->weapons.last) && var_link[17 + work->weapons.last] >= 0) {
                    var_link[14] = work->weapons.last;
                }
                if (prev != var_link[14]) {
                    gamed_weapon_changed = 1;
                    sound_play_with(0, 63, 20);
                }
            }
        }
    } else if (work->open == 1) {
        if (menu_panel_released(&work->weapons, pad)) {
            work->weapons.state = 3;
        } else if (menu_unfold_get() >= 256) {
            menu_panel_cursor(&work->weapons, pad);
            if (work->weapons.state == 3) {
                work->weapons.state = 2;
            }
        }
    } else {
        if (work->open == 4) {
            return;
        }
        if (var_link[14] >= 0) {
            n = menu_unfold_get();
            if (n >= 255) {
                return;
            }
            menu_panel_draw_at(work, ot, &work->weapons, n / 4, 0);
        }
        work->weapons.timer = 0;
        return;
    }
    menuweapon_update(work, ot);
}

// The weapon equipped (or the last) loaded for the cell.
void menuweapon_load_current(menu_work *work)
{
    int id;

    id = work->weapons.cur.id;
    if (id == -1) {
        id = work->weapons.last;
    }
    if (id != -1) {
        menu_image_load_fixed(menuweapon_image(id), 1);
    }
}

// The menus' weapon set-up (fifth of menuman_inits).
void menuweapon_init(menu_work *work)
{
    work->routines[1] = menuweapon_act;
    work->weapons.cur.id = -1;
    work->weapons.cur.cell = 1;
    work->weapons.state = 0;
    work->weapons.timer = 0;
    work->weapons.cur.pos = 0;
    work->weapons.last = -1;
    work->active |= 2;
    menuweapon_kept = 0;
    menu_panel_style(&work->weapons, 1, menuweapon_draw_cell);
    menuweapon_get_images();
    menuweapon_load_current(work);
}

void menuweapon_die(menu_work *work)
{
    work->active &= ~2;
}

void menuweapon_forget(void)
{
    menuweapon_kept = 0;
}
