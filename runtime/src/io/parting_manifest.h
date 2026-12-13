#ifndef PYLATKMC_PARTING_MANIFEST_H
#define PYLATKMC_PARTING_MANIFEST_H
#include "config_reader.h"
#include "state.h"
#ifdef PYLATKMC_OBSERVE
typedef struct {
    char binary[65], slab[65], input[65];
    long long nx, ny, nz, atoms, seed;
    int ni, cr, ready, vacancy_capacity;
    double prefactor;
} PartingIdentity;
int parting_snapshot_hash(const unsigned char *, size_t, char hex[65]);
int parting_identify(PartingIdentity *, const InputConfig *, const Lattice *, const State *);
int parting_manifest(const PartingIdentity *, const InputConfig *, const char *dir,
                     int rank, int run_rc, const char *commit);
#endif
#endif
