# Portable detection logic: no ESP-IDF includes, unit-tested on the PC (tests/host).
idf_component_register(SRCS "src/gb_frame.c" "src/gb_csi.c" "src/gb_params.c" "src/gb_calib.c"
                       INCLUDE_DIRS "include")
