#ifdef XULU_NATIVE_LAUNCH

#include <nds.h>
#include <stdio.h>

#include "twl-launch-ipc.h"
#include "twl-native-boot.h"
#include "xulu_native_bin.h"
#include "nrio_v2_bin.h"
#include <string.h>

// The bundled NRIO V2 is position-independent apart from its header
// pointers (FIX_BSS only). Patch the staged RAM image, never the file.
bool patchStagedHomebrew(u8 *image, u32 size, u32 target)
{
    const u8 *driver = nrio_v2_bin;
    const u32 span = 1u << 14;
    if (nrio_v2_bin_size < 128 || nrio_v2_bin_size > span ||
        driver[13] != 14 || driver[14] != 8) return false;
    const u32 base = xulu_twl_word(driver + 0x40);
    if (xulu_twl_word(driver + 0x44) - base != nrio_v2_bin_size ||
        xulu_twl_word(driver + 0x5c) - base > span) return false;
    for (u32 off = 0; off + 12 <= size; off += 4) {
        u8 *slot = image + off;
        if (*slot != *driver || memcmp(slot, driver, 12)) continue;
        if (size - off < span || slot[15] < 14) return false;
        u32 address = xulu_twl_word(slot + 0x40);
        if (!address) address = xulu_twl_word(slot + 0x68) - 0x80;
        if (address != target + off) return false;
        u8 capacity = slot[15];
        memcpy(slot, driver, nrio_v2_bin_size);
        memset(slot + nrio_v2_bin_size, 0, span - nrio_v2_bin_size);
        slot[15] = capacity;
        for (unsigned i = 0x40; i < 0x80; i += 4) {
            if (i == 0x60 || i == 0x64) continue; // ID and features
            u32 ptr = xulu_twl_word(driver + i) - base + address;
            memcpy(slot + i, &ptr, sizeof(ptr));
        }
        return true;
    }
    return true; // No DLDI slot needed for self-contained homebrew.
}

extern void xulu_twl_enter_passme(void) __attribute__((noreturn));

void runNativeTwlRetail(uint32_t slot, uint32_t size, uint32_t header_hash, bool enhanced)
{
    volatile struct xulu_twl_layout_mailbox *mailbox = XULU_TWL_LAYOUT;
    const u8 saved_vram = VRAM_D_CR;
    const u16 saved_exmem = REG_EXMEMCNT;

    VRAM_D_CR = VRAM_ENABLE | VRAM_D_LCD;
    volatile u32 *const loader = (volatile u32 *)0x06860000;
    for (unsigned i = 0; i < xulu_native_bin_size / 4; ++i)
        loader[i] = ((const u32 *)xulu_native_bin)[i];
    loader[8] = enhanced ? XULU_NATIVE_DSI : XULU_NATIVE_DS_FROM_DSI;
    loader[9] = slot;
    loader[10] = size;
    loader[11] = header_hash;
    VRAM_D_CR = VRAM_ENABLE | VRAM_D_ARM7_0x06020000;
    REG_EXMEMCNT |= ARM7_OWNS_ROM | ARM7_OWNS_CARD;

    *(vu32 *)0x02fffffc = 0;
    *(vu32 *)0x02fffe04 = 0xe59ff018;
    *(vu32 *)0x02fffe24 = 0x02fffe04;
    mailbox->mbk[0] = *(const u32 *)xulu_native_bin;
    mailbox->ready = 0;
    mailbox->request = XULU_TWL_HANDOFF_PREPARE;
    DC_FlushAll();
    for (unsigned frame = 0; frame < 60; ++frame) {
        swiWaitForVBlank();
        DC_InvalidateRange((const void *)mailbox, sizeof(*mailbox));
        if (mailbox->ready == XULU_TWL_HANDOFF_READY) {
            swiWaitForVBlank();
            irqDisable(IRQ_ALL);
            if (!enhanced && (REG_SCFG_EXT & BIT(31))) setCpuClock(false);
            mailbox->request = XULU_TWL_HANDOFF_RELEASE;
            DC_FlushRange((const void *)mailbox, sizeof(*mailbox));
            xulu_twl_enter_passme();
        }
        if (mailbox->ready == XULU_TWL_HANDOFF_BAD_VRAM) break;
    }
    mailbox->request = 0;
    DC_FlushRange((const void *)mailbox, sizeof(*mailbox));
    VRAM_D_CR = saved_vram;
    REG_EXMEMCNT = saved_exmem;
    puts("ARM7 could not start the N-Card loader.");
}

#endif
