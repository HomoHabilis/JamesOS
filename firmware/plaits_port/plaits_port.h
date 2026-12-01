/* SPDX-License-Identifier: GPL-3.0-only */
/* JamesOS's port header for the Plaits package mounted at firmware/plaits
 * (a git submodule; that repository is the only place its code is edited).
 * The package's upstream/plaits_host.h finds this file by its place beside
 * the mount point. It gives the package the JamesOS definitions it uses:
 * product and polyphony switches, the output rate, the two timing-diagnostic
 * hooks, table placement and the Braids wavetable hook. */
#ifndef JAMESOS_PLAITS_PORT_H_
#define JAMESOS_PLAITS_PORT_H_

#include "../product.h"
#include "../hal/fm1_audio_rate.h"
#include "../hal/fm1_drum_profile.h"
#include "../src/instrument_failure_job_profile.h"
#include "../target/include/fm1_fast_const.h"
#include "../braids/braids_wt_waves_pack.h"

#endif /* JAMESOS_PLAITS_PORT_H_ */
