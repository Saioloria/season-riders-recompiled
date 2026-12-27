#include "hooks.h"

#include "options.h"
#include "original.h"

#define EVERY 5

static comparison_t step = {.name = "physics step", .every = EVERY};
static comparison_t two = {.name = "collision of two", .every = EVERY};
static comparison_t all = {.name = "collision of all", .every = EVERY};

static void run(comparison_t *comparison, uint32_t address, recomp_func_t lifted)
{
    if (!options.verify) {
        lifted();
        return;
    }
    comparison->address = address;
    original_compare(comparison, lifted);
}

void hook_step_world(void)
{
    run(&step, address_step_world, lifted_step_world);
}

void hook_collide_two(void)
{
    run(&two, address_collide_two, lifted_collide_two);
}

void hook_collide_all(void)
{
    run(&all, address_collide_all, lifted_collide_all);
}

void hook_physics_report(void)
{
    original_report(&step);
    original_report(&two);
    original_report(&all);
}
