file(GLOB_RECURSE SRC_UI ${CMAKE_SOURCE_DIR} "ui/*.c")

idf_component_register(SRCS "main.c" ${SRC_UI}
                       PRIV_REQUIRES driver spi_flash lvgl esp_lvgl_port xfv032qv01a
                       INCLUDE_DIRS ".")
