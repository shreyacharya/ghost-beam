# Portable detection logic: no ESP-IDF includes, unit-tested on the PC (tests/host).
idf_component_register(SRCS "src/gb_frame.c" "src/gb_csi.c" "src/gb_params.c" "src/gb_calib.c"
                            "src/gb_detector.c" "src/gb_arming.c" "src/gb_policy.c" "src/gb_csvline.c" "src/gb_chan.c"
                            "src/gb_mac.c" "src/gb_join.c" "src/gb_press.c"
                       INCLUDE_DIRS "include")
