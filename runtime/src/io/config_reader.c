#include "config_reader.h"

#include <ctype.h>
#include <errno.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#ifdef PYLATKMC_OBSERVE
#include <math.h>
#include "kmc.h"   /* KmcStopRule */

/* Strict parsers for the [observe] keys: the whole value must parse. */
static int parse_u64_strict(const char *qual, const char *val, uint64_t *out)
{
    char *end = NULL;
    errno = 0;
    /* strtoull takes "-1" and wraps it; a sign is never a count. */
    if (*val == '\0' || *val == '-' || *val == '+' || isspace((unsigned char)*val))
        goto bad;
    unsigned long long v = strtoull(val, &end, 10);
    if (errno == ERANGE || end == val || *end != '\0') goto bad;
    *out = (uint64_t)v;
    return 0;
bad:
    fprintf(stderr, "input_config_load: %s = '%s' is not a non-negative integer "
                    "that fits in 64 bits\n", qual, val);
    return -EINVAL;
}

static int parse_double_strict(const char *qual, const char *val, double *out)
{
    char *end = NULL;
    errno = 0;
    double v = strtod(val, &end);
    if (*val == '\0' || end == val || *end != '\0' || errno == ERANGE || !isfinite(v)) {
        fprintf(stderr, "input_config_load: %s = '%s' is not a finite number\n", qual, val);
        return -EINVAL;
    }
    *out = v;
    return 0;
}
#endif

/* Minimal INI parser. Supported syntax:
 *   [section]
 *   key = value    # or ; comment
 *   blank lines
 *
 * Keys are stored as section.key (case-sensitive). */

static char *lstrip(char *s) {
    while (*s && isspace((unsigned char)*s)) s++;
    return s;
}
static void rstrip(char *s) {
    size_t n = strlen(s);
    while (n > 0 && isspace((unsigned char)s[n - 1])) s[--n] = 0;
}
static void strip_inline_comment(char *s) {
    for (char *p = s; *p; ++p) {
        if (*p == '#' || *p == ';') { *p = 0; return; }
    }
}

static int set_key(InputConfig *cfg, const char *section, const char *key, const char *val)
{
    char qual[128];
    int n = snprintf(qual, sizeof qual, "%s.%s", section, key);
    if (n < 0 || n >= (int)sizeof qual) return -EINVAL;

    if (strcmp(qual, "run.max_steps")       == 0) cfg->max_steps       = strtoull(val, NULL, 10);
    else if (strcmp(qual, "run.max_time_s") == 0) cfg->max_time_s      = strtod(val, NULL);
    else if (strcmp(qual, "run.sample_every")  == 0) cfg->sample_every  = strtoull(val, NULL, 10);
    else if (strcmp(qual, "run.summary_every") == 0) cfg->summary_every = strtoull(val, NULL, 10);
    else if (strcmp(qual, "run.base_seed")     == 0) cfg->base_seed     = strtoull(val, NULL, 10);
    else if (strcmp(qual, "paths.ratetable_path")  == 0)
        snprintf(cfg->ratetable_path,  sizeof cfg->ratetable_path,  "%s", val);
    else if (strcmp(qual, "paths.initconfig_path") == 0)
        snprintf(cfg->initconfig_path, sizeof cfg->initconfig_path, "%s", val);
    else if (strcmp(qual, "paths.output_root") == 0)
        snprintf(cfg->output_root,     sizeof cfg->output_root,     "%s", val);
    else if (strcmp(qual, "physics.temperature_K") == 0) cfg->temperature_K = strtod(val, NULL);
    else if (strcmp(qual, "physics.overpotential_phi_eV") == 0)
        cfg->overpotential_phi_eV = strtod(val, NULL);
    else if (strcmp(qual, "physics.dissolution_prefactor_Hz") == 0)
        cfg->dissolution_prefactor_Hz = strtod(val, NULL);
    else if (strcmp(qual, "physics.max_dissolution_events") == 0)
        cfg->max_dissolution_events = strtoull(val, NULL, 10);
    else if (strcmp(qual, "physics.detached_removal_every") == 0)
        cfg->detached_removal_every = strtoull(val, NULL, 10);
    else if (strcmp(qual, "validation.rng_replay_path") == 0)
        snprintf(cfg->rng_replay_path, sizeof cfg->rng_replay_path, "%s", val);
#ifdef PYLATKMC_OBSERVE
    else if (strcmp(qual, "observe.targets_s") == 0) {
        if (cfg->n_targets) return -EINVAL;
        for (;;) {
            char *end;
            double previous = cfg->n_targets ? cfg->targets[cfg->n_targets-1] : 0;
            errno = 0;
            double t = strtod(val, &end);
            if (end == val || errno || !isfinite(t) || t <= previous || cfg->n_targets == 256)
                return -EINVAL;
            cfg->targets[cfg->n_targets++] = t;
            while (isspace((unsigned char)*end)) ++end;
            if (!*end) break;
            if (*end != ',') return -EINVAL;
            val = end + 1;
        }
    }
    else if (!strcmp(qual, "run.write_xyz") || !strcmp(qual, "run.write_log") ||
             !strcmp(qual, "physics.frozen_base") || !strcmp(qual, "observe.parting") ||
             !strcmp(qual, "observe.snapshots")) {
        if (strcmp(val, "0") && strcmp(val, "1")) return -EINVAL;
        int on = *val == '1';
        if (!strcmp(qual, "run.write_xyz")) cfg->write_xyz = on;
        else if (!strcmp(qual, "run.write_log")) cfg->write_log = on;
        else if (!strcmp(qual, "physics.frozen_base")) cfg->frozen_base = on;
        else if (!strcmp(qual, "observe.snapshots")) cfg->snapshots = on;
        else cfg->parting = on;
    }
    else if (strcmp(qual, "observe.event_counts") == 0) {
        uint64_t v = 0;
        if (parse_u64_strict(qual, val, &v) != 0) return -EINVAL;
        if (v > 1) {
            fprintf(stderr, "input_config_load: observe.event_counts = '%s' is not 0 or 1\n", val);
            return -EINVAL;
        }
        cfg->observe_event_counts = v;
    }
    else if (strcmp(qual, "observe.fixed_clock_count") == 0)
        return parse_u64_strict(qual, val, &cfg->observe_fixed_clock_count);
    else if (strcmp(qual, "observe.fixed_clock_hz") == 0)
        return parse_double_strict(qual, val, &cfg->observe_fixed_clock_hz);
    else if (strcmp(qual, "run.stop_rule") == 0) {
        if (strcmp(val, "max_time") == 0)
            cfg->stop_rule = KMC_STOP_MAX_TIME;
        else if (strcmp(val, "sample_after_max_time") == 0)
            cfg->stop_rule = KMC_STOP_SAMPLE_AFTER_MAX_TIME;
        else {
            fprintf(stderr, "input_config_load: run.stop_rule '%s' is not "
                            "max_time or sample_after_max_time\n", val);
            return -EINVAL;
        }
    }
    else if (strcmp(section, "observe") == 0) {
        /* A misspelt [observe] key would leave its stream off without a word. */
        fprintf(stderr, "input_config_load: unknown key '%s' (the [observe] keys are "
                        "event_counts, parting, snapshots, targets_s, fixed_clock_count and fixed_clock_hz)\n", qual);
        return -EINVAL;
    }
#endif
    else {
        fprintf(stderr, "input_config_load: unknown key '%s'\n", qual);
        /* Non-fatal; unknown keys are ignored. */
    }
    return 0;
}

/* If path is non-empty and relative (no leading '/'), prepend dir.
 * Strips a leading "./" from path before joining so "foo/./bar" doesn't appear
 * in printed diagnostics. */
static void resolve_relative(char *path, size_t cap, const char *dir)
{
    if (!path || !*path || !dir || !*dir) return;
    if (path[0] == '/') return;
    const char *p = path;
    while (p[0] == '.' && p[1] == '/') p += 2;
    char tmp[1024];
    int n = snprintf(tmp, sizeof tmp, "%s/%s", dir, p);
    if (n < 0 || n >= (int)sizeof tmp) return;
    snprintf(path, cap, "%s", tmp);
}

int input_config_load(InputConfig *out, const char *path)
{
    if (!out || !path) return -EINVAL;
    memset(out, 0, sizeof(*out));

    /* Defaults. */
    out->max_steps       = 1000000ULL;
    out->max_time_s      = 0.0;
    out->sample_every    = 1000ULL;
    out->summary_every   = 0ULL;
    out->base_seed       = 42ULL;
#ifdef PYLATKMC_OBSERVE
    out->write_xyz = out->write_log = 1;
    out->input_path = path;
#endif
    out->temperature_K   = 500.0;
    snprintf(out->output_root, sizeof out->output_root, "%s", "./output");

    FILE *fp = fopen(path, "r");
    if (!fp) {
        fprintf(stderr, "input_config_load: open(%s): %s\n", path, strerror(errno));
        return -errno;
    }

    char section[64] = {0};
#ifdef PYLATKMC_OBSERVE
    char line[8192];
#else
    char line[1024];
#endif
    int  lineno = 0;
    while (fgets(line, sizeof line, fp)) {
        lineno++;
#ifdef PYLATKMC_OBSERVE
        if (!strchr(line, '\n') && !feof(fp)) { fclose(fp); return -EINVAL; }
#endif
        strip_inline_comment(line);
        char *s = lstrip(line);
        rstrip(s);
        if (*s == 0) continue;

        if (*s == '[') {
            char *end = strchr(s, ']');
            if (!end) { fclose(fp); return -EPROTO; }
            *end = 0;
#ifdef PYLATKMC_OBSERVE
            /* A section name the buffer cannot hold would be truncated into a
             * different, shorter name, turning a long section.key (which fails
             * below) into a short unknown key that is only warned about. */
            if (strlen(s + 1) >= sizeof section) {
                fprintf(stderr, "input_config_load: %s:%d: section name of %zu "
                                "characters is too long (max %zu)\n",
                        path, lineno, strlen(s + 1), sizeof section - 1);
                fclose(fp);
                return -EINVAL;
            }
#endif
            snprintf(section, sizeof section, "%s", s + 1);
            continue;
        }

        char *eq = strchr(s, '=');
        if (!eq) {
            fprintf(stderr, "input_config_load: %s:%d missing '=': '%s'\n",
                    path, lineno, s);
            continue;
        }
        *eq = 0;
        char *key = s;       rstrip(key);
        char *val = eq + 1;  val = lstrip(val); rstrip(val);
#ifdef PYLATKMC_OBSERVE
        /* Fails here: a bad [observe] value or run.stop_rule, an unknown
         * [observe] key, and a section.key of 128+ characters (set_key's
         * buffer). Without the option set_key's result is ignored, as it
         * always was, so those are skipped (unknown keys with a warning). */
        int key_rc = set_key(out, section, key, val);
        if (key_rc != 0) {
            fprintf(stderr, "input_config_load: %s:%d: rejected '%s.%s'\n",
                    path, lineno, section, key);
            fclose(fp);
            return key_rc;
        }
#else
        set_key(out, section, key, val);
#endif
    }
    /* A read error (a folder, say) must not pass as a file of all defaults. */
    if (ferror(fp)) {
        int err = errno ? errno : EIO;
        fprintf(stderr, "input_config_load: read(%s): %s\n", path, strerror(err));
        fclose(fp);
        return -err;
    }
    fclose(fp);

#ifdef PYLATKMC_OBSERVE
    if ((out->n_targets || out->snapshots) && !out->parting) return -EINVAL;
    if (out->parting) {
        if (!out->n_targets) out->targets[out->n_targets++] = 2.0;
        if (!out->sample_every || out->observe_fixed_clock_count) return -EINVAL;
    }
#endif
    /* Resolve relative paths against the input file's directory. */
    char ini_dir[512];
    snprintf(ini_dir, sizeof ini_dir, "%s", path);
    char *slash = strrchr(ini_dir, '/');
    if (slash) *slash = 0;
    else snprintf(ini_dir, sizeof ini_dir, "%s", ".");
    resolve_relative(out->ratetable_path,  sizeof out->ratetable_path,  ini_dir);
    resolve_relative(out->initconfig_path, sizeof out->initconfig_path, ini_dir);
    resolve_relative(out->output_root,     sizeof out->output_root,     ini_dir);
    resolve_relative(out->rng_replay_path, sizeof out->rng_replay_path, ini_dir);

    /* The runtime computes Arrhenius rates at startup as
     * prefactor * exp(-Ea / (kB * T)) from this temperature (rates are NOT
     * baked at codegen). A non-positive or non-finite T would divide by zero,
     * invert the exponent, or propagate NaN into every rate — reject it early.
     * (`!(T > 0)` also catches NaN.) */
    if (!(out->temperature_K > 0.0)) {
        fprintf(stderr,
                "input_config_load: physics.temperature_K must be > 0 K, got %.6g\n",
                out->temperature_K);
        return -EINVAL;
    }

    return 0;
}
