#include "gb/gb_params.h"

gb_params_t gb_params_default(void)
{
    return (gb_params_t){
        .block_frames = 100,
        .steady_blocks = 10,
        .steady_eps = 0.05f,
        .noise_min = 0.01f,
        .smooth_frames = 10,
        .threshold = 3.0f,
        .trigger_frames = 3,
        .cooldown_ms = 2000,
        .obstruct_ms = 30000,
        .adapt_rate = 0.001f,
        .link_timeout_ms = 2000,
        .relink_keep_ms = 10000,
        .obstruct_recal_ms = 300000,
    };
}
