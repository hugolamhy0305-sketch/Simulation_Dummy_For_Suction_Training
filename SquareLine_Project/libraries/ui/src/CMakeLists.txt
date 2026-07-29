SET(SOURCES ui_Main_User_Interface.c
    ui_IR_Screen.c
    ui_Pressure_Screen.c
    ui.c
    ui_comp_hook.c
    ui_helpers.c
    ui_events.c
    ui_img_img_slider_png.c
    ui_img_img_slider2_png.c)

add_library(ui ${SOURCES})
