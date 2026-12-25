#include "sdkconfig.h"
#include "nodes.h"

void app_main(void)
{
#if CONFIG_GB_ROLE_A
    node_a_run();
#else
    node_b_run();
#endif
}
