/*-----------------------------------------------------------------
 Copyright (C) 2005 - 2013
	Michael "Chishm" Chisholm
	Dave "WinterMute" Murphy
	Claudio "sverx"

 This program is free software; you can redistribute it and/or
 modify it under the terms of the GNU General Public License
 as published by the Free Software Foundation; either version 2
 of the License, or (at your option) any later version.

 This program is distributed in the hope that it will be useful,
 but WITHOUT ANY WARRANTY; without even the implied warranty of
 MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 GNU General Public License for more details.

 You should have received a copy of the GNU General Public License
 along with this program; if not, write to the Free Software
 Foundation, Inc., 51 Franklin Street, Fifth Floor, Boston, MA  02110-1301, USA.

------------------------------------------------------------------*/
#include <nds.h>
#include <nds/fifocommon.h>
#include <nds/fifomessages.h>
#include <stdio.h>
#include <fat.h>
#include <sys/stat.h>
#include <limits.h>

#include <string.h>
#include <unistd.h>

#include "args.h"
#include "file_browse.h"
#include "font.h"
#include "hbmenu_consolebg.h"

#include "iconTitle.h"
#include "nds_loader_arm9.h"
#include "read_card.h"
#include "ndsheaderbanner.h"
#include "dldi_tools.h"
#include "dldi_binaries.h"
#include "launcherData.h"
#include "tonccpy.h"
#include "nrio_card.h"

/*#define NDS_HEADER			0x02FFFE00
#define NDS_HEADER_POKEMON	0x02FFF000
#define TWL_HEADER			0x02FFE000*/

#ifdef XULU_NATIVE_LAUNCH
#include "retail-header.h"
#include "twl-launch.h"

#ifdef XULU_HAS_DS_HOMEBREW
// Only direct DS homebrew selections use the staged handoff. Leave
// DSi-capable apps and handlers with extra arguments to Deluxe.
static bool dsHomebrew(const std::string& name) {
    const size_t n = name.size();
    if (n < 4 || strcasecmp(name.c_str() + n - 4, ".nds")) return false;
    FILE *f = fopen(name.c_str(), "rb");
    if (!f) return false;
    unsigned char header[0x13];
    bool ds = fread(header, 1, sizeof(header), f) == sizeof(header) && header[0x12] == 0;
    fclose(f);
    return ds;
}

#endif

static bool nativeNCard;
static bool ncardDetectedByArm7;
#endif

using namespace std;

volatile int err = 0;

volatile bool GUIINIT = false;
volatile bool usingSD = false;
volatile bool slot1Available = false;
volatile bool dsiSDAvailable = false;
volatile bool autoBoot = true;

void InitGUI (void) {
	if (GUIINIT)return;
	GUIINIT = true;
	iconTitleInit();
	videoSetModeSub(MODE_4_2D);
	vramSetBankC(VRAM_C_SUB_BG);
	int bgSub = bgInitSub(3, BgType_Bmp8, BgSize_B8_256x256, 1, 0);
	PrintConsole *console = consoleInit(0, 0, BgType_Text4bpp, BgSize_T_256x256, 4, 6, false, false);
	dmaCopy(hbmenu_consolebgBitmap, bgGetGfxPtr(bgSub), 256*256);
	ConsoleFont font;
	font.gfx = (u16*)fontTiles;
	font.pal = (u16*)fontPal;
	font.numChars = 95;
	font.numColors = (fontPalLen / 2);
	font.bpp = 4;
	font.asciiOffset = 32;
	font.convertSingleColor = true;
	consoleSetFont(console, &font);
	dmaCopy(hbmenu_consolebgPal, BG_PALETTE_SUB, 256*2);
	BG_PALETTE_SUB[255] = RGB15(31,31,31);
	keysSetRepeat(25,5);
	consoleSetWindow(console, 1, 1, 30, 22);
}


int exitProgram(void) {
	if (!GUIINIT)InitGUI();
	if (err != 0)iprintf("Bootloader returned error %d\n", err);
	// iprintf("Press A to power off.");
	while(1) {
		swiWaitForVBlank();
		scanKeys();
		if (!keysHeld())break;
	}
	while (1) {
		swiWaitForVBlank();
		scanKeys();
		if (keysDown() != 0)break;
	}
	systemShutDown();
	return 0;
}

int FileBrowser() {
	InitGUI();
	consoleClear();
	while(1) {
		swiWaitForVBlank();
		scanKeys();
		if (!keysHeld())break;
	}
		
	if (slot1Available) {
		if (access("fat:/", F_OK) == 0)chdir("fat:/");
	} else {
		if (access("sd:/", F_OK) == 0)chdir("sd:/");	
	}
	
	vector<string> extensionList = argsGetExtensionList();
	
	while(1) {
		string filename = browseForFile(extensionList);
		// Construct a command line
		vector<string> argarray;
		if (!argsFillArray(filename, argarray)) {
			printf("Invalid NDS or arg file selected\n");
		} else {
#ifdef XULU_NATIVE_LAUNCH
            if (nativeNCard && argarray[0].compare(0, 5, "fat:/") == 0) {
                const XuluNdsKind kind = xuluNdsKind(filename.c_str());
                const bool homebrew = kind == XULU_NDS_HOMEBREW;
                bool useNative = !homebrew;
#ifdef XULU_HAS_DS_HOMEBREW
                if (homebrew && argarray.size() == 1) useNative = dsHomebrew(filename);
#endif
                if (useNative) {
                    if (kind == XULU_NDS_TWL_ONLY) puts("DSi-exclusive games are unsupported.");
                    else {
                        const bool enhanced = kind == XULU_NDS_TWL_ENHANCED;
                        puts("Loading...");
                        swiWaitForVBlank();
#ifdef XULU_HAS_DS_HOMEBREW
                        if (homebrew) xulu_launch_twl_homebrew(filename.c_str());
                        else
#endif
                            xulu_launch_twl(filename.c_str(), enhanced);
                    }
                    puts("\nA or B Back");
                    do { swiWaitForVBlank(); scanKeys(); } while (keysHeld() & (KEY_A | KEY_B));
                    do { swiWaitForVBlank(); scanKeys(); } while (!(keysDown() & (KEY_A | KEY_B)));
                    do { swiWaitForVBlank(); scanKeys(); } while (keysHeld() & (KEY_A | KEY_B));
                    continue;
                }
            }
#endif
			iprintf("Running %s with %d parameters\n", argarray[0].c_str(), argarray.size());
			// Make a copy of argarray using C strings, for the sake of runNdsFile
			vector<const char*> c_args;
			for (const auto& arg: argarray)c_args.push_back(arg.c_str());
			// Try to run the NDS file with the given arguments
			int err = runNdsFile(c_args[0], c_args.size(), &c_args[0]);
			iprintf("Start failed. Error %i\n", err);
		}
		argarray.clear();
	}
	return 0;
}

ITCM_CODE const char* getRomTid(const tNDSHeader* ndsHeader) {
	static char romTid[5];
	strncpy(romTid, ndsHeader->gameCode, 4);
	romTid[4] = '\0';
	return romTid;
}

/*void MaybeCardInit(bool doInit) {
	if (doInit) {
		// *(u32*)0x02000010 = 0xFFFFFFFF;
		swiWaitForVBlank();
		// Arm7 needs to do it's card init first
		fifoSendValue32(FIFO_USER_01, 1);
		swiWaitForVBlank();
		fifoWaitValue32(FIFO_USER_02);
		swiWaitForVBlank();
		cardInit((sNDSHeaderExt*)InitialCartHeaderTWL);
	} else {
		// fifoSendValue32(FIFO_USER_03, 1);
		// *(u32*)0x02000010 = 0;
		swiWaitForVBlank();
		fifoSendValue32(FIFO_USER_01, 1);
		swiWaitForVBlank();
		fifoWaitValue32(FIFO_USER_02);
		swiWaitForVBlank();
	}
}*/


bool InitSlot1DLDI() {
	sysSetCardOwner(BUS_OWNER_ARM9);
	
	if (REG_SCFG_MC == 0x11)return false;
#ifdef XULU_NATIVE_LAUNCH
    if (ncardDetectedByArm7) {
        dldiLoadFromBin(nrio_dldi);
        nativeNCard = true;
        return true;
    }
#endif
		
	sysSetCardOwner (BUS_OWNER_ARM9);
	
	cardInit((sNDSHeaderExt*)InitialCartHeaderTWL);
		
	if (access("sd:/slot1.dldi", F_OK) == 0) {
		myDldiLoadFromFile("sd:/slot1.dldi");
		return true;
	}
	
	sNDSHeaderExt* cartHeader = (sNDSHeaderExt*)InitialCartHeaderTWL;
	
	if (!memcmp(cartHeader->gameCode, "DSPI", 4) || !memcmp(cartHeader->gameCode, "NTRJ", 4)) { // DSpico
		autoBoot = false;
		dldiLoadFromBin(pico_dldi);
		picoInit(false);
		return true;
	} else if (!memcmp(cartHeader->gameCode, "ASMA", 4)) {
		if (!memcmp(cartHeader->gameTitle, "MEDIAPLAYER", 11)) { dldiLoadFromBin(gmtf_dldi); } else { dldiLoadFromBin(r4tf_dldi); }
		return true;
	} else if (!memcmp(cartHeader->gameCode, "ASME", 4)) {
		if (!memcmp(cartHeader->gameTitle, "EDGE_", 5)) {
			dldiLoadFromBin(edge_dldi);
		} else {
			dldiLoadFromBin(cyclods_dldi);
		}
		return true;
	} else if (!memcmp(cartHeader->gameCode, "VCKE", 4) || !memcmp(cartHeader->gameCode, "AEAE", 4)) {
		dldiLoadFromBin(cycloievo_dldi);
		return true;
	} else if (!memcmp(cartHeader->gameCode, "ACEK", 4) || !memcmp(cartHeader->gameCode, "YCEP", 4) || !memcmp(cartHeader->gameCode, "AHZH", 4) || 
			   !memcmp(cartHeader->gameCode, "CHPJ", 4) || !memcmp(cartHeader->gameCode, "ADLP", 4) || !memcmp(cartHeader->gameCode, "YF7E", 4) ||
			   !memcmp(cartHeader->gameCode, "AL3K", 4) || !memcmp(cartHeader->gameCode, "AL3P", 4) ||!memcmp(cartHeader->gameCode, "ALXE", 4) ||
			   !memcmp(cartHeader->gameTitle, "QMATETRIAL", 10) || !memcmp(cartHeader->gameTitle, "R4DSULTRA", 9) // R4iDSN/R4 Ultra
	) {
		if (!memcmp(cartHeader->gameCode, "YF7E", 4) || !memcmp(cartHeader->gameCode, "AL3K", 4)) {
			dldiLoadFromBin(ak2cmd24_dldi);
		} else {
			dldiLoadFromBin(ak2_dldi);
		}
		return true;
	} else if (!memcmp(cartHeader->gameCode, "ABJJ", 4)) {
		dldiLoadFromBin(ez5n_dldi);
		return true;
	} else if (!memcmp(cartHeader->gameCode, "AOUJ", 4)) {
		dldiLoadFromBin(r4idsn_dldi);
		return true;
	} else if (!memcmp(cartHeader->gameCode, "TTDS", 4) || !memcmp(cartHeader->gameCode, "R4GD", 4) || !memcmp(cartHeader->gameCode, "YQNY", 4) || 
			   !memcmp(cartHeader->gameCode, "ALXX", 4) || !memcmp(cartHeader->gameCode, "AWUP", 4) || !memcmp(cartHeader->gameCode, "ABXK", 4) ||
			   !memcmp(cartHeader->gameCode, "YS8E", 4) ||
			   !memcmp(cartHeader->gameTitle, "20130628ver", 11)
			) {
		if (memcmp(cartHeader->gameCode, "TTDS", 4) && memcmp(cartHeader->gameCode, "YQNY", 4) && 
			memcmp(cartHeader->gameCode, "AWUP", 4) && memcmp(cartHeader->gameCode, "YS8E", 4)
			) {
			ResetSlot();
			cardInit((sNDSHeaderExt*)InitialCartHeaderTWL);
		}
		dldiLoadFromBin(ttio_dldi);
		return true;
	} else if (!memcmp(cartHeader->gameCode, "####", 4)) {
		dldiLoadFromBin(scds_dldi);
		return true;
	} else if (!memcmp(cartHeader->gameCode, "DSGB", 4)) {
#ifdef XULU_NATIVE_LAUNCH
        nativeNCard = true;
#else
		InitCartNandReadMode((u32)(*(u32*)(InitialCartHeaderTWL + 0x08)));
		tonccpy((u8*)0x027FFE00, (u8*)InitialCartHeaderTWL, 0x200);
#endif
		dldiLoadFromBin(nrio_dldi);
		return true;
	} else if (!memcmp(cartHeader->gameCode, "ASQE", 4)) {
		dldiLoadFromBin(ez5i_dldi);
		return true;
	} /* else if (!memcmp(cartHeader->gameCode, "AMFE", 4)) {
		tonccpy((u8*)0x027FFE00, (u8*)InitialCartHeaderTWL, 0x200);
		dldiLoadFromBin(m3ds_dldi);
		return true;
	} else if (!memcmp(cartHeader->gameCode, "AMFE", 4) || !memcmp(cartHeader->gameCode, "ANPE", 4) || !memcmp(cartHeader->gameCode, "CHPJ", 4)) {
		dldiLoadFromBin(m3i_dldi);
		return true;*
	} else if (!memcmp(cartHeader->gameCode, "AL3E", 4)) {
		dldiLoadFromBin(acep_dldi);
		return true;
	} else if (!memcmp(cartHeader->gameCode, "ALXX", 4)) {
		dldiLoadFromBin(ds2_dldi);
		return true;
	}*/
		
	return false;
}


int main(void) {
	defaultExceptionHandler();
		
	fifoWaitValue32(FIFO_USER_01);
#ifdef XULU_NATIVE_LAUNCH
    ncardDetectedByArm7 = fifoGetValue32(FIFO_USER_01) == 2;
#endif

	u32 currentButton = 0;
	
	if (!isDSiMode()) {
		InitGUI();
		printf ("\n\n\n\n\n\n\n\n\n\n      Unsupported Console!\n");
		return exitProgram();
	}
	bool skipSlot1Init = false;
	
	scanKeys();
	swiWaitForVBlank();
	currentButton = keysCurrent();
	switch (currentButton) {
		case KEY_X: { skipSlot1Init = true; } break;
	}
	
		
    if (!skipSlot1Init && InitSlot1DLDI()) {
#ifdef XULU_NATIVE_LAUNCH
        if (nativeNCard) {
            slot1Available = xulu_mount_twl_cart();
            InitGUI();
            if (!slot1Available || !xulu_finish_twl_save()) {
                puts(slot1Available ? "Previous save writeback failed." : xulu_twl_mount_error());
                puts("B  Continue on SD");
                do { swiWaitForVBlank(); scanKeys(); } while (!(keysDown() & KEY_B));
                nativeNCard = false;
                slot1Available = false;
                usingSD = true;
            }
        } else
#endif
        {
            slot1Available = fatMountSimple("fat", dldiGet());
        }
    }

	if (autoBoot && slot1Available) {
		scanKeys();
		swiWaitForVBlank();
		currentButton = keysCurrent();
		switch (currentButton) {
			case 0: {
				if(access("fat:/_picoboot.nds", F_OK) == 0) {
					usingSD = false;
					const char *argarray[1] = { "fat:/_picoboot.nds" };
					err = runNdsFile("fat:/_picoboot.nds", 1, argarray);
					return exitProgram();
				}
			}
		}
	}
	
	dsiSDAvailable = fatMountSimple("sd", get_io_dsisd());
	
	if (!slot1Available && !dsiSDAvailable) {
		InitGUI();
		printf ("\n\n\n\n\n\n\n\n\n\n     No filesystems found!\n");
		return exitProgram();
	}
	
	err = FileBrowser();
	return exitProgram();
}

