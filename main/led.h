#pragma once
/* Status LED on CONFIG_GB_LED_GPIO. */

/* node-a: plain on/off. */
void led_init(void);
void led_toggle(void);

/* node-b: patterns, in ascending priority; the highest active one is shown. */
typedef enum {
    GB_LED_IDLE,        /* off */
    GB_LED_ARMED,       /* 50 ms blip every 2 s */
    GB_LED_EXIT_DELAY,  /* 2 Hz blink */
    GB_LED_CALIBRATING, /* 1 Hz blink */
    GB_LED_CROSSING,    /* solid, 500 ms */
    GB_LED_OBSTRUCTED,  /* 5 Hz blink */
    GB_LED_LINK_LOST,   /* double blink every second */
} gb_led_pattern_t;

void gb_led_start(int gpio);            /* own task */
void gb_led_set_base(gb_led_pattern_t p);
void gb_led_flash_crossing(void);       /* CROSSING for 500 ms, then back to the base pattern */
