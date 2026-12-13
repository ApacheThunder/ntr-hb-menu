# Both processors use XuluMenu's Slot-1 startup. Deluxe has a separate
# four-argument init_keycode for other cards. Keep the two ABIs distinct.
ifneq ($(strip $(XULUMENU_DIR)),)
XULU_SLOT := xulu-read_card.twl.o xulu-encryption.twl.o
XULU_SLOT_FLAGS := -Dinit_keycode=xulu_init_keycode -Dapply_keycode=xulu_apply_keycode \
                   -Dcrypt_64bit_up=xulu_crypt_64bit_up -DgEncrData=xulu_EncrData

# The .twl object suffix places the extra ARM7 buffers in DSi WRAM.
xulu-%.twl.o: $(XULUMENU_DIR)/arm9/source/slot1/%.c
	$(CC) $(CFLAGS) $(XULU_SLOT_FLAGS) -MMD -MP -c $< -o $@
endif
