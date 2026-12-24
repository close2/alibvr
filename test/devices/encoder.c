// Rotary encoders with bouncing contacts.
//   ENCODER 0 C0 C1 2      number 0, contacts A and B, steps per click
//   TURN 0 5 4000 600 50   5 clicks (negative: backwards), 4000 us per step, bounces up to
//                          600 us, shortest pulse 50 us (all decimal)
//   NUDGE 0 2 4000 ...     the same, but the knob stops 2 steps after a click and falls back
#include <stdlib.h>

#include "simulator.h"

typedef struct {
  char pins[2][4];
  int steps_per_click, position;
  double step_us, bounce_us, shortest_us;
  int target, after;          // in steps
  int value[2];
} encoder_t;
static encoder_t encoders[2];

typedef struct { encoder_t *encoder; int contact, value; } change_t;

static void change(void *param) {
  change_t *c = param;
  c->encoder->value[c->contact] = c->value;
  set_pin(c->encoder->pins[c->contact], c->value);
  free(c);
}

static void change_at(double us, encoder_t *e, int contact, int value) {
  change_t *c = malloc(sizeof(change_t));
  *c = (change_t) {e, contact, value};
  after_us(us, change, c);
}

// The contacts are open (high) if the knob rests at position 0.  In the positive
// direction A closes first: AB = 11 01 00 10
static int level(int contact, int position) {
  static const int levels[2][4] = {{1, 0, 0, 1}, {1, 1, 0, 0}};
  return levels[contact][position & 3];
}

static void step(void *param) {
  encoder_t *e = param;
  if (e->position == e->target) {
    if (e->after == e->target) return;
    e->target = e->after;
  }
  const int previous = e->position;
  e->position += e->target > e->position ? 1 : -1;
  for (int contact = 0; contact < 2; contact++) {
    const int value = level(contact, e->position);
    if (value == level(contact, previous)) continue;
    // An odd number of changes with random pauses.
    double t = 1;
    if (e->bounce_us > 0) {
      while (t < e->bounce_us) {
        change_at(t, e, contact, value);
        t += e->shortest_us + rand() % 200;
        change_at(t, e, contact, !value);
        t += e->shortest_us + rand() % 200;
      }
    }
    change_at(t, e, contact, value);
  }
  after_us(e->step_us, step, e);
}

static int command(const char *line) {
  unsigned n, steps;
  int count;
  char a[4], b[4];
  double us, bounce, shortest;
  if (sscanf(line, "ENCODER %u %2s %2s %u", &n, a, b, &steps) == 4) {
    encoder_t *e = &encoders[n];
    strcpy(e->pins[0], a);
    strcpy(e->pins[1], b);
    e->steps_per_click = steps;
    for (int i = 0; i < 2; i++) {
      e->value[i] = 1;
      set_pin(e->pins[i], 1);
    }
    return 1;
  }
  const int turn = sscanf(line, "TURN %u %d %lf %lf %lf", &n, &count, &us, &bounce, &shortest) == 5;
  if (!turn && sscanf(line, "NUDGE %u %d %lf %lf %lf", &n, &count, &us, &bounce, &shortest) != 5) return 0;
  encoder_t *e = &encoders[n];
  e->step_us = us;
  e->bounce_us = bounce;
  e->shortest_us = shortest;
  e->target = e->position + count * (turn ? e->steps_per_click : 1);
  e->after = turn ? e->target : e->position;
  after_us(1, step, e);
  return 1;
}
DEVICE(command)
