#ifdef XULU_NATIVE_LAUNCH

#include <nds.h>
#include <stdio.h>

#include "twl-launch-ipc.h"
#include "twl-native-boot.h"
#include "xulu_native_bin.h"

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
