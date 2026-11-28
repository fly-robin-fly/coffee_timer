SET(SOURCES ui_Screen1.c
    ui.c
    ui_comp_hook.c
    ui_helpers.c
    fonts/ui_font_DynaPuff_54.c
    fonts/ui_font_DynaPuff_170.c
    fonts/ui_font_DynaPuff_110.c)

add_library(ui ${SOURCES})
