#include "pykmc_out.h"

#include <errno.h>
#include <string.h>

#include "events_base.h"   /* SP_NI, SP_FE, SP_CR */

int pykmc_out_open(PykmcOutWriter *w, const char *path, int detached_cols)
{
    if (!w || !path) return -EINVAL;
    memset(w, 0, sizeof(*w));
    w->fp = fopen(path, "w");
    if (!w->fp) return -errno;
    /* Column header. v0.2 schema; see pykmc_out.h for the column meanings. */
    if (detached_cols)
        fputs("# step time_s dt_s n_vac k_tot k_event Ea_eV proc_id site"
              " n_det_Ni n_det_Fe n_det_Cr\n", w->fp);
    else
        fputs("# step time_s dt_s n_vac k_tot k_event Ea_eV proc_id site\n", w->fp);
    return 0;
}

/* 0, or -EIO if any write to the stream failed or the final flush (in
 * fclose) did: a short write (a full disk, a file-size limit) is sticky in
 * ferror, and buffered data shows only at the flush. */
int pykmc_out_close(PykmcOutWriter *w)
{
    if (!w || !w->fp) return 0;
    int failed = ferror(w->fp);
    if (fclose(w->fp) != 0) failed = 1;
    w->fp = NULL;
    return failed ? -EIO : 0;
}

int pykmc_out_write_row(PykmcOutWriter *w,
                        uint64_t step, double time_s, double dt_s,
                        int32_t n_vac, double k_tot,
                        double k_event, double Ea_eV,
                        int32_t proc_id, int32_t site,
                        const uint64_t *n_det)
{
    if (!w || !w->fp) return -EINVAL;
    if (n_det) {
        fprintf(w->fp,
                "%llu %.17g %.17g %d %.6e %.6e %.4f %d %d %llu %llu %llu\n",
                (unsigned long long)step,
                time_s, dt_s, n_vac,
                k_tot, k_event, Ea_eV,
                proc_id, site,
                (unsigned long long)n_det[SP_NI],
                (unsigned long long)n_det[SP_FE],
                (unsigned long long)n_det[SP_CR]);
        return 0;
    }
    fprintf(w->fp,
            "%llu %.17g %.17g %d %.6e %.6e %.4f %d %d\n",
            (unsigned long long)step,
            time_s, dt_s, n_vac,
            k_tot, k_event, Ea_eV,
            proc_id, site);
    return 0;
}
