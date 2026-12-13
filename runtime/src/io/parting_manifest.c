/* Capture inputs before the first draw and publish after all replica files close. */
#include "parting_manifest.h"
#ifdef PYLATKMC_OBSERVE
#include <errno.h>
#include <inttypes.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef __APPLE__
#include <CommonCrypto/CommonDigest.h>
#else
#include <openssl/evp.h>
#endif
#include "events_base.h"
#include "json_mini.h"
#include "kmcfmt.h"
#include "kmc.h"
#include "proclist.h"

int parting_snapshot_hash(const unsigned char *data, size_t n, char hex[65])
{
    unsigned char hash[32];
#ifdef __APPLE__
    if (!CC_SHA256(data, (CC_LONG)n, hash)) return -EIO;
#else
    if (!EVP_Digest(data, n, hash, NULL, EVP_sha256(), NULL)) return -EIO;
#endif
    for (int i = 0; i < 32; ++i) snprintf(hex + 2*i, 3, "%02x", hash[i]);
    return 0;
}

static int digest(const char *path, char hex[65], uint64_t *size)
{
    unsigned char block[65536], hash[32];
    FILE *fp = fopen(path, "rb");
    if (!fp) return -EIO;
#ifdef __APPLE__
    CC_SHA256_CTX ctx;
    int ok = CC_SHA256_Init(&ctx);
#else
    EVP_MD_CTX *ctx = EVP_MD_CTX_new();
    int ok = ctx && EVP_DigestInit_ex(ctx, EVP_sha256(), NULL);
#endif
    *size = 0;
    size_t n;
    while (ok && (n = fread(block, 1, sizeof block, fp)) > 0) {
        *size += n;
#ifdef __APPLE__
        ok = CC_SHA256_Update(&ctx, block, (CC_LONG)n);
#else
        ok = EVP_DigestUpdate(ctx, block, n);
#endif
    }
#ifdef __APPLE__
    ok = ok && CC_SHA256_Final(hash, &ctx);
#else
    ok = ok && EVP_DigestFinal_ex(ctx, hash, NULL);
    EVP_MD_CTX_free(ctx);
#endif
    if (ferror(fp)) ok = 0;
    if (fclose(fp) || !ok) return -EIO;
    for (int i = 0; i < 32; ++i) snprintf(hex + 2*i, 3, "%02x", hash[i]);
    return 0;
}

int parting_identify(PartingIdentity *id, const InputConfig *cfg,
                     const Lattice *lat, const State *st)
{
    uint64_t bytes;
    if (digest(cfg->binary_path, id->binary, &bytes) ||
        digest(cfg->input_path, id->input, &bytes) ||
        digest(cfg->initconfig_path, id->slab, &bytes)) return -EIO;
    KmcMap map;
    if (kmcfmt_mmap(&map, cfg->initconfig_path, "KMCICv01")) return -EINVAL;
    int bad = json_find_int(map.header, map.header_len, "seed", &id->seed) ||
              json_find_int(map.header, map.header_len, "nx", &id->nx) ||
              json_find_int(map.header, map.header_len, "ny", &id->ny) ||
              json_find_int(map.header, map.header_len, "n_atom_layers", &id->atoms);
    kmcfmt_unmap(&map);
    id->nz = lat->n_layers;
    if (bad || id->seed < 0 || id->nx < 3 || id->ny < 3 || id->nz > 128 ||
        id->nx > lat->n_sites || id->ny > lat->n_sites ||
        id->atoms < 3 || id->atoms >= id->nz ||
        id->nx * id->ny != lat->n_sites / id->nz) return -EINVAL;
    for (int i = 0; i < lat->n_sites; ++i) {
        int z = lat->layer_index[i];
        if ((z >= id->atoms) != (st->species[i] == SP_VACANT)) return -EINVAL;
        if (z < 2) continue;
        id->ni += st->species[i] == SP_NI;
        id->cr += st->species[i] == SP_CR;
    }
    id->vacancy_capacity = st->n_vac_max;
    /* The pilot models have a single Cr dissolution prefactor. */
    for (int i = 0; i < pylatkmc_n_procs; ++i) {
        const RateConst *rate = &pylatkmc_rate_table[i];
        if (!rate->is_electrochemical) continue;
        double hz = cfg->dissolution_prefactor_Hz > 0
                    ? cfg->dissolution_prefactor_Hz : rate->prefactor_Hz;
        if (id->prefactor && id->prefactor != hz) return -EINVAL;
        id->prefactor = hz;
    }
    id->ready = 1;
    return 0;
}

int parting_manifest(const PartingIdentity *id, const InputConfig *cfg, const char *dir,
                     int rank, int run_rc, const char *commit)
{
    char path[1024], tmp[1024], dest[1024], hex[65];
    uint64_t size;
    snprintf(tmp, sizeof tmp, "%s/manifest.json.tmp", dir);
    snprintf(dest, sizeof dest, "%s/manifest.json", dir);
    const char *launch = getenv("PYLATKMC_LAUNCH_ID");
    if (launch && (strlen(launch) != 32 || strspn(launch, "0123456789abcdef") != 32))
        return -EINVAL;
    FILE *fp = fopen(tmp, "wx");
    if (!fp) return -EIO;
    fprintf(fp, "{\"schema\":3,\"model\":\"%s\",\"commit\":\"%s\",\"rank\":%d,"
                "\"rng\":\"xoshiro256++\",\"base_seed\":%" PRIu64 ",\"slab_seed\":%lld,"
                "\"binary_sha256\":\"%s\",\"input_sha256\":\"%s\",\"slab_sha256\":\"%s\","
                "\"shape\":[%lld,%lld,%lld],\"n_alloy\":%lld,\"alloy\":{\"Ni\":%d,\"Cr\":%d},"
                "\"base\":\"%s\",\"write_log\":%d,\"write_xyz\":%d,\"parting\":1,"
                "\"temperature_K\":%.17g,\"phi_eV\":%.17g,\"sample_every\":%" PRIu64 ","
                "\"max_steps\":%" PRIu64 ",\"max_time_s\":%.17g,\"run_rc\":%d,",
            PARTING_MODEL, commit, rank, cfg->base_seed, id->seed, id->binary, id->input,
            id->slab, id->nx, id->ny, id->nz, id->atoms-2, id->ni, id->cr,
            cfg->frozen_base ? "frozen" : "legacy", cfg->write_log, cfg->write_xyz,
            cfg->temperature_K, cfg->overpotential_phi_eV, cfg->sample_every,
            cfg->max_steps, cfg->max_time_s, run_rc);
    fprintf(fp, "\"launch_id\":\"%s\",\"snapshots\":%d,", launch ? launch : "", cfg->snapshots);
    fprintf(fp, "\"detached_removal_every\":%" PRIu64 ",\"max_dissolution_events\":%" PRIu64 ","
                "\"vacancy_capacity\":%d,\"dissolution_prefactor_Hz\":%.17g,"
                "\"effective_prefactor_Hz\":%.17g,\"stop_rule\":\"%s\",",
            cfg->detached_removal_every, cfg->max_dissolution_events,
            id->vacancy_capacity, cfg->dissolution_prefactor_Hz, id->prefactor,
            cfg->stop_rule == KMC_STOP_SAMPLE_AFTER_MAX_TIME ? "sample_after_max_time" : "max_time");
#ifdef PYLATKMC_INCREMENTAL
    fputs("\"incremental\":1,", fp);
#else
    fputs("\"incremental\":0,", fp);
#endif
#ifdef PYLATKMC_REPLAY_ORDER
    fputs("\"replay\":1,", fp);
#else
    fputs("\"replay\":0,", fp);
#endif
#ifdef PYLATKMC_INCREMENTAL_ORACLE
    fputs("\"oracle\":1,", fp);
#else
    fputs("\"oracle\":0,", fp);
#endif
    fputs("\"targets_s\":[", fp);
    for (int i = 0; i < cfg->n_targets; ++i)
        fprintf(fp, "%s%.17g", i ? "," : "", cfg->targets[i]);
    fputs("],\"files\":{", fp);
    const char *names[] = {"summary.json", "parting.jsonl", "event_counts.csv",
                           cfg->snapshots ? "snapshots.bin" : NULL,
                           cfg->write_log ? "pykmc.out" : NULL,
                           cfg->write_xyz ? "trajkmc.xyz" : NULL};
    for (size_t i = 0; i < sizeof names / sizeof names[0]; ++i) {
        if (!names[i]) continue;
        snprintf(path, sizeof path, "%s/%s", dir, names[i]);
        if (digest(path, hex, &size)) { fclose(fp); return -EIO; }
        fprintf(fp, "%s\"%s\":{\"bytes\":%" PRIu64 ",\"sha256\":\"%s\"}",
                i ? "," : "", names[i], size, hex);
    }
    fputs("}}\n", fp);
    int failed = ferror(fp);
    if (fclose(fp) || failed || rename(tmp, dest)) return -EIO;
    return 0;
}
#endif
