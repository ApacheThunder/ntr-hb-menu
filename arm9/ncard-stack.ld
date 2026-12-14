/* Save restore nests file verification and libfat calls on the ARM9 stack. */
ASSERT(__sbss_end + 0x2800 <= __sp_usr,
       "HBMenu Deluxe N-Card needs 10 KiB of ARM9 stack")
