/* What File 2 says of a scenario, for the page HOST of online play (pages/host.c). Its own list begins with the training, which cannot be hosted. */
#include "common.h"
#include "port/text/lines.h"

char **func_001C1A40(s32 scenario);

char **get_scenario_description_lines(s32 scenario) {
    return english_list(func_001C1A40(scenario + 1));
}
