#include "fsm.h"
#include "bits.h"
#include "iom361_r4.h"
#include <stddef.h>

const transition_t fsm_table[N_STATES][N_EVENTS] =
{
    /* NONE                 OPEN                  CLOSE
       FINISHED             BEAM                  FIRE                  UNSAFE */
    [CLOSED] =
    {
        {CLOSED, A_NONE},    {OPENING, A_OPEN},    {CLOSED, A_NONE},
        {CLOSED, A_NONE},    {CLOSED, A_NONE},     {OPENING, A_OPEN},     {CLOSED, A_NONE}
    },
    [OPENING] =
    {
        {OPENING, A_NONE},   {OPENING, A_NONE},    {OPENING, A_NONE},
        {HELD_OPEN, A_HOLD}, {OPENING, A_NONE},    {OPENING, A_NONE},     {SAFETY_STOP, A_STOP}
    },
    [HELD_OPEN] =
    {
        {HELD_OPEN, A_NONE}, {HELD_OPEN, A_NONE},  {CLOSING, A_CLOSE},
        {HELD_OPEN, A_NONE}, {HELD_OPEN, A_NONE},  {HELD_OPEN, A_NONE},   {HELD_OPEN, A_NONE}
    },
    [CLOSING] =
    {
        {CLOSING, A_NONE},   {OPENING, A_OPEN},    {CLOSING, A_NONE},
        {CLOSED, A_SHUT},    {SAFETY_STOP, A_STOP},{OPENING, A_OPEN},     {SAFETY_STOP, A_STOP}
    },
    [SAFETY_STOP] =
    {
        {SAFETY_STOP, A_NONE}, {SAFETY_STOP, A_NONE}, {SAFETY_STOP, A_NONE},
        {OPENING, A_OPEN},     {SAFETY_STOP, A_NONE}, {OPENING, A_OPEN}, {SAFETY_STOP, A_NONE}
    }
};

void fsm_init(fsm_t *door, time_t now)
{
    if (door == NULL)
    {
        return;
    }

    *door = (fsm_t){0};
    door->state = CLOSED;
    door->entered = now;
}

state_t fsm_step(state_t state, event_t event, action_t *action)
{
    if (action != NULL)
    {
        *action = A_NONE;
    }

    if ((unsigned)state >= N_STATES || (unsigned)event >= N_EVENTS)
    {
        return state;
    }

    transition_t transition = fsm_table[state][event];
    if (action != NULL)
    {
        *action = transition.action;
    }

    return transition.next;
}

static event_t choose_event(const fsm_t *door, time_t now,
                            bool motion, bool beam)
{
    double elapsed = difftime(now, door->entered);

    if (door->fire_mode)
    {
        if (door->state == OPENING && elapsed >= 3)
        {
            return E_FINISHED;
        }

        return E_FIRE;
    }

    if (door->unsafe)
    {
        return E_UNSAFE;
    }

    switch (door->state)
    {
        case CLOSED:
            return motion ? E_OPEN : E_NONE;

        case OPENING:
            return elapsed >= 3 ? E_FINISHED : E_NONE;

        case HELD_OPEN:
            return door->quiet && difftime(now, door->quiet_since) >= 5
                   ? E_CLOSE : E_NONE;

        case CLOSING:
            if (beam)
            {
                return E_BEAM;
            }
            if (motion)
            {
                return E_OPEN;
            }
            return elapsed >= 3 ? E_FINISHED : E_NONE;

        case SAFETY_STOP:
            return elapsed >= 2 ? E_FINISHED : E_NONE;

        default:
            return E_NONE;
    }
}

void fsm_update(fsm_t *door, const reading_t *r, uint32_t switches)
{
    if (door == NULL || r == NULL)
    {
        return;
    }

    bool motion = (switches & 1u) != 0;
    bool beam = (switches & 2u) != 0;
    bool old_fire = door->fire_mode;
    bool old_unsafe = door->unsafe;

    if (r->temp_c >= 57.0f)
    {
        door->fire_mode = true;
    }
    else if (r->temp_c < 45.0f)
    {
        door->fire_mode = false;
    }

    /* Chosen normal range; fire evacuation takes priority over it. */
    door->unsafe = r->temp_c < 0.0f || r->temp_c > 50.0f
                   || r->rh_pct < 20.0f || r->rh_pct > 80.0f;

    if (old_unsafe && !door->unsafe && door->state == SAFETY_STOP)
    {
        door->entered = r->t;
    }

    if (old_fire && !door->fire_mode)
    {
        door->quiet = false;
    }

    if (door->state == HELD_OPEN)
    {
        if (motion || beam || door->unsafe)
        {
            door->quiet = false;
        }
        else if (!door->quiet)
        {
            door->quiet = true;
            door->quiet_since = r->t;
        }
    }

    event_t event = choose_event(door, r->t, motion, beam);
    action_t action;
    door->state = fsm_step(door->state, event, &action);

    if (action != A_NONE)
    {
        door->entered = r->t;
        door->quiet = false;

        switch (action)
        {
            case A_OPEN:
                door->leds = 1u;
                break;

            case A_CLOSE:
                door->leds = 2u;
                break;

            case A_HOLD:
                door->quiet = !motion && !beam && !door->unsafe;
                door->quiet_since = r->t;
                door->leds = 0;
                break;

            default:
                door->leds = 0;
                break;
        }
    }

    door->leds = (door->leds & 3u) | (door->fire_mode ? 4u : 0u);
}

const char *fsm_state_name(state_t state)
{
    static const char *const names[N_STATES] =
    {
        "CLOSED", "OPENING", "HELD_OPEN", "CLOSING", "SAFETY_STOP"
    };

    return (unsigned)state < N_STATES ? names[state] : "?";
}

uint32_t fsm_rgb(state_t state)
{
    static const uint8_t colors[N_STATES][3] =
    {
        {0, 0, 255}, {0, 255, 0}, {0, 255, 255},
        {255, 255, 0}, {255, 0, 0}
    };

    if ((unsigned)state >= N_STATES)
    {
        return 0;
    }

    return build_rgb_reg(1, colors[state][0], colors[state][1], colors[state][2]);
}

uint32_t fsm_status_pack(state_t state, uint32_t leds, bool fire_mode)
{
    uint32_t word = 0;
    word = set_field(word, 0, 3, (uint32_t)state);
    word = set_field(word, 3, 3, leds);
    return set_field(word, 6, 1, fire_mode);
}

void fsm_status_unpack(uint32_t word, state_t *state, uint32_t *leds,
                       bool *fire_mode)
{
    if (state != NULL)
    {
        *state = (state_t)get_field(word, 0, 3);
    }

    if (leds != NULL)
    {
        *leds = get_field(word, 3, 3);
    }

    if (fire_mode != NULL)
    {
        *fire_mode = get_field(word, 6, 1) != 0;
    }
}