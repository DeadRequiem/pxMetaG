// Save/restore of the VRAM palette rows (cluts) to a spare area just above them.
#include "sdk.h"
#include "palette.h"

RECT palette_rect = { 768, 226, 256, 30 }; // where the cluts live in VRAM
RECT palette_saved = { 768, 196, 256, 30 }; // the copy

void DG_StorePalette(void)
{
    MoveImage(&palette_rect, palette_saved.x, palette_saved.y);
}

void DG_ReloadPalette(void)
{
    MoveImage(&palette_saved, palette_rect.x, palette_rect.y);
}
