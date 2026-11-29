/**
 * @file    test_lift.c
 * @brief   Console-free unit tests for the v1.0 lift FSM.
 *
 * Build:  make test
 */
#include <stdio.h>

#include "lift.h"

static int checks_run;
static int checks_failed;

#define CHECK(condition)                                                   \
    do {                                                                   \
        checks_run++;                                                      \
        if (!(condition)) {                                                \
            printf("FAIL %s:%d: %s\n", __FILE__, __LINE__, #condition);    \
            checks_failed++;                                               \
        }                                                                  \
    } while (0)

static LiftEventMask run(Lift *lift, int ticks)
{
    LiftEventMask all = LIFT_EV_NONE;
    int i;

    for (i = 0; i < ticks; i++) {
        all |= lift_step(lift);
    }
    return all;
}

static void test_travel_and_serve(void)
{
    Lift lift;
    LiftEventMask events;

    lift_init(&lift, 1);
    CHECK(lift.current_floor == 1);
    CHECK(lift.state == LIFT_IDLE);
    CHECK(lift_request(&lift, 3));

    events = run(&lift, 5);
    CHECK((events & LIFT_EV_ARRIVED) != 0u);
    CHECK((events & LIFT_EV_DOORS_OPENED) != 0u);
    CHECK((events & LIFT_EV_SERVED) != 0u);
    CHECK(lift.current_floor == 3);
    CHECK(lift.state == LIFT_DOOR_OPEN);
    CHECK(lift.request_count == 0);
    CHECK(lift.served_count == 1UL);
    CHECK(lift.last_wait_ticks == 5UL);
    CHECK(lift.clock == 5UL);

    run(&lift, 4);
    CHECK(lift.state == LIFT_IDLE);
    CHECK(lift.clock == 9UL);
}

static void test_top_of_shaft(void)
{
    Lift lift;

    lift_init(&lift, 12);
    CHECK(lift_request(&lift, 13));

    run(&lift, 3);
    CHECK(lift.current_floor == 13);
    CHECK(lift.state == LIFT_DOOR_OPEN);
    CHECK(lift.served_count == 1UL);
    CHECK(lift.current_floor <= FLOOR_MAX);

    run(&lift, 4);
    CHECK(lift.state == LIFT_IDLE);
    CHECK(lift.current_floor == 13);
    CHECK(lift.direction == DIR_NONE);
}

static void test_bottom_of_shaft(void)
{
    Lift lift;

    lift_init(&lift, 2);
    CHECK(lift_request(&lift, 1));

    run(&lift, 3);
    CHECK(lift.current_floor == 1);
    CHECK(lift.state == LIFT_DOOR_OPEN);
    CHECK(lift.served_count == 1UL);
    CHECK(lift.current_floor >= FLOOR_MIN);
}

static void test_validation_and_capacity(void)
{
    Lift lift;
    Lift full;

    lift_init(&lift, 1);
    CHECK(!lift_request(&lift, 0));
    CHECK(!lift_request(&lift, 14));
    CHECK(!lift_request(NULL, 4));
    CHECK(lift_request(&lift, 4));
    CHECK(!lift_request(&lift, 4)); /* duplicate */
    CHECK(lift_pending(&lift) == 1);
    CHECK(lift_has_request(&lift, 4));
    CHECK(!lift_has_request(&lift, 5));

    lift_init(&full, 1);
    full.request_count = LIFT_QUEUE_CAP; /* force the boundary */
    CHECK(!lift_request(&full, 7));
}

static void test_emergency(void)
{
    Lift lift;

    lift_init(&lift, 1);
    CHECK(lift_request(&lift, 5));
    CHECK(lift_trigger_emergency(&lift));
    CHECK(!lift_trigger_emergency(&lift));
    CHECK(lift.state == LIFT_EMERGENCY);
    CHECK(!lift_request(&lift, 9));

    run(&lift, 20);
    CHECK(lift.state == LIFT_EMERGENCY);
    CHECK(lift.current_floor == 1);
    CHECK(lift.clock == 20UL);
    CHECK(lift.served_count == 0UL);
    CHECK(lift.request_count == 1);

    CHECK(lift_resolve_emergency(&lift));
    CHECK(!lift_resolve_emergency(&lift));
    CHECK(lift.state == LIFT_IDLE);
    CHECK(lift.direction == DIR_NONE);
}

static void test_reverse_after_sweep(void)
{
    Lift lift;

    lift_init(&lift, 5);
    CHECK(lift_request(&lift, 9));

    run(&lift, 13); /* serve 9 at t=9, doors close and idle at t=13 */
    CHECK(lift.served_count == 1UL);
    CHECK(lift.current_floor == 9);
    CHECK(lift.state == LIFT_IDLE);

    /* A request below the idle car must reverse the sweep. */
    CHECK(lift_request(&lift, 2));
    run(&lift, 1);
    CHECK(lift.state == LIFT_MOVING_DOWN);
    CHECK(lift.direction == DIR_DOWN);
    CHECK(lift.target_floor == 2);

    run(&lift, 14); /* arrive at floor 2 at t=28 */
    CHECK(lift.served_count == 2UL);
    CHECK(lift.current_floor == 2);
    CHECK(lift.last_served_floor == 2);
    CHECK(lift.last_wait_ticks == 15UL); /* created at t=13, served at t=28 */
    CHECK(lift.state == LIFT_DOOR_OPEN);
}

static void test_current_floor_request(void)
{
    Lift lift;

    lift_init(&lift, 5);
    CHECK(lift_request(&lift, 5));

    run(&lift, 1);
    CHECK(lift.state == LIFT_DOOR_OPEN);
    CHECK(lift.served_count == 1UL);
    CHECK(lift.last_wait_ticks == 1UL);
}

int main(void)
{
    test_travel_and_serve();
    test_top_of_shaft();
    test_bottom_of_shaft();
    test_validation_and_capacity();
    test_emergency();
    test_reverse_after_sweep();
    test_current_floor_request();

    printf("%d checks, %d failure(s)\n", checks_run, checks_failed);
    return (checks_failed == 0) ? 0 : 1;
}
