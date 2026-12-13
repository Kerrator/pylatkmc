#ifndef PYLATKMC_PARTING_H
#define PYLATKMC_PARTING_H

#include "state.h"

#ifdef PYLATKMC_OBSERVE
#include "observe.h"
#include "config_reader.h"

typedef struct Parting Parting;

int parting_open(State *, const Lattice *, const InputConfig *, Observe *, const char *dir);
void parting_selection(Parting *, KmcTime next, int proc, int site, int chemical);
void parting_end_event(Parting *);
void parting_reject(Parting *);
void parting_actions(Parting *, const State *, const StateAction *, int n);
int parting_after_step(Parting *, const State *);
int parting_close(State *, int run_rc);
#endif
#endif
