#include <nds.h>
#include <nds/memory.h>

#include <maxmod7.h>

#include "read_card.h"

#ifdef XULU_NATIVE_LAUNCH
#include "twl-launch-ipc.h"
#include "slot1/read_card.h"
#include <string.h>

static void report_twl_layout(void)
{
    if (XULU_TWL_LAYOUT->request != XULU_TWL_LAYOUT_REQUEST ||
        XULU_TWL_LAYOUT->ready == XULU_TWL_LAYOUT_READY) return;
    XULU_TWL_LAYOUT->mbk[0] = REG_MBK6;
    XULU_TWL_LAYOUT->mbk[1] = REG_MBK7;
    XULU_TWL_LAYOUT->mbk[2] = REG_MBK8;
    XULU_TWL_LAYOUT->scfg_ext = REG_SCFG_EXT;
    XULU_TWL_LAYOUT->dsi_mode = isDSiMode();
    XULU_TWL_LAYOUT->ready = XULU_TWL_LAYOUT_READY;
}

static void service_twl_handoff(void)
{
    const u32 request = XULU_TWL_LAYOUT->request;
    if (request == XULU_TWL_CARD_INIT_REQUEST && !XULU_TWL_LAYOUT->ready) {
        u32 board = 0;
        const u32 status = xulu_slot1_enter_data_mode(&board);
        XULU_TWL_LAYOUT->mbk[0] = status;
        XULU_TWL_LAYOUT->mbk[1] = board;
        XULU_TWL_LAYOUT->ready = XULU_TWL_CARD_INIT_DONE;
        return;
    }
    if (request == XULU_TWL_HANDOFF_PREPARE) {
        if (!XULU_TWL_LAYOUT->ready) {
            const u32 entry = *(const vu32 *)XULU_TWL_LOADER_ENTRY;
            XULU_TWL_LAYOUT->mbk[1] = entry;
            XULU_TWL_LAYOUT->ready = entry == XULU_TWL_LAYOUT->mbk[0]
                ? XULU_TWL_HANDOFF_READY : XULU_TWL_HANDOFF_BAD_VRAM;
        }
    } else if (request == XULU_TWL_HANDOFF_RELEASE &&
               XULU_TWL_LAYOUT->ready == XULU_TWL_HANDOFF_READY) {
        REG_IME = 0;
        ((void (*)(void))XULU_TWL_LOADER_ENTRY)();
    }
}

#endif

#define InitialCartHeaderTWL 0x02FFC000 // System Menu keeps cart's header here (if cart is present) on initial boot of any DSiWare!

volatile bool exitflag = false;

void powerButtonCB() { exitflag = true; }

void VblankHandler() { }
void VcountHandler() { inputGetAndSend(); }

/*int WaitForArm9Check() {
	fifoWaitValue32(FIFO_USER_01);
	swiWaitForVBlank();
	// if (fifoCheckValue32(FIFO_USER_03))cardInit((sNDSHeaderExt*)InitialCartHeaderTWL);
	// if (*(u32*)0x02000010 == 0xFFFFFFFF)cardInit((sNDSHeaderExt*)InitialCartHeaderTWL);
	cardInit((sNDSHeaderExt*)InitialCartHeaderTWL);
	fifoSendValue32(FIFO_USER_02, 1);
	swiWaitForVBlank();
	while(1)swiWaitForVBlank();
	return 0;
}*/

int main(void) {
	readUserSettings();
	ledBlink(0);
	
	irqInit();
	
	initClockIRQ();
	fifoInit();
	touchInit();
	
	mmInstall(FIFO_MAXMOD);
	
	SetYtrigger(80);
	
	installSoundFIFO();
	installSystemFIFO();
	
	irqSet(IRQ_VCOUNT, VcountHandler);
	irqSet(IRQ_VBLANK, VblankHandler);
	
	irqEnable(IRQ_VBLANK | IRQ_VCOUNT);
	
	setPowerButtonCB(powerButtonCB);
	
	if (isDSiMode()) {
		i2cWriteRegister(0x4A, 0x12, 0x00);	// Press power-button for auto-reset
		i2cWriteRegister(0x4A, 0x70, 0x01);	// Bootflag = Warmboot/SkipHealthSafety
	}
	
#ifdef XULU_NATIVE_LAUNCH
    sNDSHeaderExt *const header = (sNDSHeaderExt *)InitialCartHeaderTWL;
    const bool ncard_detected = cardInit(header) == 0 && !memcmp(header->gameCode, "DSGB", 4);
    fifoSendValue32(FIFO_USER_01, ncard_detected ? 2 : 1);
#else
	cardInit((sNDSHeaderExt*)InitialCartHeaderTWL);
	fifoSendValue32(FIFO_USER_01, 1);
#endif
	
	swiWaitForVBlank();
	// return WaitForArm9Check();
    while (1) {
        swiWaitForVBlank();
#ifdef XULU_NATIVE_LAUNCH
        report_twl_layout();
        service_twl_handoff();
#endif
    }
	return 0;
}

