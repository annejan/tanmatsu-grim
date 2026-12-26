idf_component_register(
	SRCS
		"main.c"
	PRIV_REQUIRES
		esp_lcd
		fatfs
		nvs_flash
		badge-bsp
		pax-gfx
		scummvm
	INCLUDE_DIRS
		"."
	# ScummVM's own patch archive for Grim Fandango (GPL, 9 KB): the engine
	# does not start without it next to the game. main.c writes it there.
	EMBED_FILES
		"../components/scummvm/scummvm/dists/engine-data/grim-patch.lab"
)
