set(srcs "main.c" "upd_ui.c" "gfx.c" "fonts.c" "uifont.c" "sprites.c" "clock.c" "web_assets.c" "net.c" "control.c" "settings.c" "ota.c" "bootmode.c" "console.c" "update.c" "ble.c" "weather.c"
         "fx_common.c" "fx_plasma.c" "fx_cube.c" "fx_tunnel.c" "fx_lava.c" "fx_life.c"
         "fx_hud.c" "fx_quest.c" "fx_rpg.c"
         "fx_starry.c" "fx_earthrise.c" "fx_sakura.c"
         "fx_synth.c" "fx_coloso.c" "fx_gears.c" "fx_rain.c" "fx_blackhole.c" "fx_goal.c" "fx_weather.c" "fx_classic.c" "fx_feria.c" "fx_onix.c" "fx_relax.c" "fx_sculpt.c" "fx_metal.c" "fx_custom.c" "fx_dunes.c" "fx_lorenz.c" "fx_flow.c" "fx_balloons.c" "fx_kaleido.c" "fx_tinta.c")

# The watch system: Marea Solsticial toolkit, gestures, shell and apps
list(APPEND srcs "ui.c" "ui_fonts.c" "ui_icons.c" "input.c" "sys.c" "steps.c" "alarm.c" "audio.c" "phone.c"
                 "app_faces.c" "app_settings.c" "app_stopwatch.c" "app_torch.c" "app_alarms.c" "app_steps.c"
                 "app_music.c" "app_files.c" "usbdisk.c" "batlog.c" "bleota.c" "intro.c" "voice.c" "find.c" "app_plug.c" "bye.c" "art.c" "trans.c" "app_setup.c" "store.c" "crash.c")
list(APPEND srcs "board.c" "lcd_co5300.c" "i2c_bus.c" "pmu_axp2101.c" "rtc_pcf85063.c" "touch_ft3168.c" "imu_qmi8658.c")

# web.pack: the face picker's thumbnails (src/thumbs/), packed by tools/web_pack.py before each build.
# coloso.z: the maps of the "Coloso" face (tools/coloso_art.py)
# sky/: the skies of the "Globos" face (photos from Poly Haven, CC0), decoded when the face is shown
idf_component_register(
    SRCS ${srcs}
    INCLUDE_DIRS "."
    EMBED_FILES "web.pack" "coloso.z" "sky/amanecer.jpg" "sky/dia.jpg" "sky/atardecer.jpg" "sky/noche.jpg")

# USB disk mode: notice when the computer ejects the drive (usbdisk.c wraps esp_tinyusb's handler)
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=tud_msc_start_stop_cb")
# The last crash, kept across the restart (crash.c wraps the panic handler)
target_link_libraries(${COMPONENT_LIB} INTERFACE "-Wl,--wrap=esp_panic_handler")
