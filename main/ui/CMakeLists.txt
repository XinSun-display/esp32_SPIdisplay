SET(SOURCES screens/ui_Screen1.c
    screens/ui_Screen2.c
    screens/ui_Screen3.c
    ui.c
    components/ui_comp_hook.c
    ui_helpers.c
    images/ui_img_689278962.c
    images/ui_img_rgb_320x240_png.c
    images/ui_img_white_320x240_png.c
    fonts/ui_font_tw1616.c)

add_library(ui ${SOURCES})
