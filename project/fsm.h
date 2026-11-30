#ifndef FSM_H
#define FSM_H

#include "sensor.h"
#include <stdbool.h>
#include <stdint.h>

typedef enum
{
    CLOSED, OPENING, HELD_OPEN, CLOSING, SAFETY_STOP, N_STATES
} state_t;

typedef enum
{
    E_NONE, E_OPEN, E_CLOSE, E_FINISHED, E_BEAM, E_FIRE, E_UNSAFE, N_EVENTS
} event_t;

typedef enum
{
    A_NONE, A_OPEN, A_HOLD, A_CLOSE, A_STOP, A_SHUT
} action_t;

typedef struct
{
    state_t next;
    action_t action;
} transition_t;

typedef struct
{
    state_t state;
    time_t entered;
    time_t quiet_since;
    bool quiet;
    bool fire_mode;
    bool unsafe;
    uint32_t leds;
} fsm_t;

extern const transition_t fsm_table[N_STATES][N_EVENTS];

/* Start CLOSED with motors and fire mode off. */
void fsm_init(fsm_t *door, time_t now);

/* Look up one transition; invalid inputs preserve state and give A_NONE. */
state_t fsm_step(state_t state, event_t event, action_t *action);

/* Process one rounded reading and the two level switches. */
void fsm_update(fsm_t *door, const reading_t *r, uint32_t switches);

/* State label, or "?" for an invalid state. */
const char *fsm_state_name(state_t state);

/* Enabled RGB register value; zero for an invalid state. */
uint32_t fsm_rgb(state_t state);

/* Bits 0..2: state; 3..5: the three LEDs; 6: internal fire flag. */
uint32_t fsm_status_pack(state_t state, uint32_t leds, bool fire_mode);

/* Extract fields; NULL output pointers are allowed. */
void fsm_status_unpack(uint32_t word, state_t *state, uint32_t *leds,
                       bool *fire_mode);

#endif